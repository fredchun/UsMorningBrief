#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QIcon>
#include "market.h"
#include "brief.h"
#include "newsfeed.h"
#include "articlereader.h"
#include "memorydb.h"
#include "taiwannews.h"
#ifdef MORNING_PC_SECTOR
#include "sectorlink.h"
#endif
// CI-only entrypoint: real RSS -> same ArticleReader as Android. Never uses AI or stored user data.
static int liveEconomyProbe(QGuiApplication& app,Market& market){
 app.setQuitOnLastWindowClosed(false);ArticleReader reader(&market);QNetworkAccessManager manager;
 bool started=false;
 QObject::connect(&reader,&ArticleReader::changed,&app,[&]{
  if(!started)return;
  qInfo().noquote()<<"ARTICLE_PROBE_STAGE"<<reader.status()<<"URL"<<reader.url();
  if(reader.busy())return;
  if(reader.ready()){qInfo().noquote()<<"ARTICLE_PROBE_BODY_OK"<<reader.paragraphs().size()<<"paragraphs"<<reader.url();app.exit(0);}
  else {qWarning().noquote()<<"ARTICLE_PROBE_BODY_FAILED"<<reader.status();app.exit(2);}
 });
 QNetworkRequest req{QUrl("https://www.investing.com/rss/news_14.rss")};
 req.setTransferTimeout(12000);req.setRawHeader("Accept","application/rss+xml,application/xml,text/xml");req.setRawHeader("User-Agent","Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/153 Safari/537.36");
 auto*r=manager.get(req);
 QObject::connect(r,&QNetworkReply::finished,&app,[&]{
  const auto data=r->readAll();const auto status=r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();bool ok=r->error()==QNetworkReply::NoError;auto err=r->errorString();r->deleteLater();
  qInfo().noquote()<<"ARTICLE_PROBE_FEED"<<status<<data.size()<<"bytes";
  if(!ok){qWarning().noquote()<<"ARTICLE_PROBE_FEED_FAILED"<<err;app.exit(3);return;}
  auto rows=NewsFeed::parse(data,"Investing.com Economy","總體政策",false,24);
  for(auto v:rows){auto row=v.toMap();const QUrl url(row.value("url").toString());if(!(url.host()=="investing.com"||url.host().endsWith(".investing.com")))continue;
   qInfo().noquote()<<"ARTICLE_PROBE_SELECTED"<<row.value("title").toString()<<url.toString();
   started=true;reader.open(row);return;
  }qWarning()<<"ARTICLE_PROBE_NO_MATCHING_FEED_ITEM";app.exit(4);
 });
 QTimer::singleShot(55000,&app,[&]{qWarning()<<"ARTICLE_PROBE_TIMEOUT";app.exit(5);});
 return app.exec();
}
static int liveFedProbe(QGuiApplication& app,Market& market,bool survey){
 app.setQuitOnLastWindowClosed(false);ArticleReader reader(&market);
 QObject::connect(&reader,&ArticleReader::changed,&app,[&]{qInfo().noquote()<<"FED_PROBE_STAGE"<<reader.status();if(reader.busy())return;if(reader.ready()){qInfo()<<"FED_PROBE_BODY_OK"<<reader.paragraphs().size()<<"paragraphs";app.exit(0);}else{qWarning()<<"FED_PROBE_BODY_FAILED"<<reader.status();app.exit(2);}});
 QTimer::singleShot(0,&app,[&]{reader.open(QVariantMap{{"title",survey?"Federal Reserve Board releases results from survey of senior financial officers at banks about their strategies and practices for managing reserve balances":"Federal Reserve Board issues enforcement action with former employee of United Community Bank"},{"url",survey?"https://www.federalreserve.gov/newsevents/pressreleases/other20261120a.htm":"https://www.federalreserve.gov/newsevents/pressreleases/enforcement20261112a.htm"},{"source","Federal Reserve"}});});
 QTimer::singleShot(30000,&app,[&]{app.exit(5);});return app.exec();
}
int main(int argc,char **argv){QGuiApplication app(argc,argv);app.setApplicationName("UsMorningBrief");app.setApplicationVersion(QStringLiteral(MORNING_VERSION));app.setOrganizationName("Fred");app.setWindowIcon(QIcon(":/Morning-icon.png"));Market market;
 if(app.arguments().contains("--tw-news-self-test"))return TaiwanNews::selfTest()?0:1;
#ifdef MORNING_PC_SECTOR
 if(app.arguments().contains("--sector-self-test"))return SectorLink::selfTest(&market)?0:1;
#endif
 if(app.arguments().contains("--probe-fed"))return liveFedProbe(app,market,false);if(app.arguments().contains("--probe-fed-survey"))return liveFedProbe(app,market,true);if(app.arguments().contains("--probe-economy"))return liveEconomyProbe(app,market);if(app.arguments().contains("--self-test"))return (market.selfTest()&&NewsFeed::selfTest()&&ArticleReader::selfTest()&&MemoryDb::selfTest())?0:1;Brief brief(&market);ArticleReader reader(&market);MemoryDb memory(&brief);reader.attachMemory(&memory);QObject::connect(&reader,&ArticleReader::analysisCompleted,&memory,&MemoryDb::autoSave);QQuickStyle::setStyle("Basic");QQmlApplicationEngine engine;engine.rootContext()->setContextProperty("market",&market);
#ifdef MORNING_PC_SECTOR
 SectorLink sectorLink(&market);
 engine.rootContext()->setContextProperty("sectorLink",&sectorLink);
#else
 engine.rootContext()->setContextProperty("sectorLink",QVariant());
#endif
 TaiwanNews twNews;QObject::connect(&twNews,&TaiwanNews::externalRequested,&brief,&Brief::openUrl);engine.rootContext()->setContextProperty("taiwanNews",&twNews);
 engine.rootContext()->setContextProperty("brief",&brief);engine.rootContext()->setContextProperty("articleReader",&reader);engine.rootContext()->setContextProperty("memoryDb",&memory);engine.loadFromModule("Fred.MorningBrief","Main");if(engine.rootObjects().isEmpty())return 1;
 if(app.arguments().contains("--tw-news-ui-smoke")){auto *root=engine.rootObjects().first();root->setProperty("width",390);root->setProperty("height",760);QTimer::singleShot(0,&app,[root,&app]{if(!QMetaObject::invokeMethod(root,"openTaiwanNews"))app.exit(2);});QTimer::singleShot(1300,&app,[root,&app]{bool ok=root->property("taiwanNewsOpen").toBool();qInfo()<<(ok?"TW_NEWS_UI_OK":"TW_NEWS_UI_FAIL");app.exit(ok?0:3);});}
#ifdef MORNING_PC_SECTOR
 if(app.arguments().contains("--pc-ui-smoke")){
  auto *root=engine.rootObjects().first();
  if(app.arguments().contains("--mobile-layout")){root->setProperty("width",390);root->setProperty("height",760);}

  QTimer::singleShot(0,&app,[root,&app]{if(!QMetaObject::invokeMethod(root,"openSector"))app.exit(2);});
  QTimer::singleShot(1300,&app,[root,&app]{bool ok=root->property("sectorOpen").toBool();qInfo()<< (ok?"PC_SECTOR_UI_OK":"PC_SECTOR_UI_FAIL");app.exit(ok?0:3);});
 }
#endif
 return app.exec();}
