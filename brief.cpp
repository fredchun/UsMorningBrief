#include "brief.h"
#include "src/marketnews.h"
#include <QDesktopServices>
#include <QGuiApplication>
#include <cmath>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif
namespace {
const QStringList syms={"^IXIC","^SOX","TSM","NVDA","TAIFEX_NIGHT","DX-Y.NYB"};
bool webUrl(const QString&s){QUrl u(s);return u.isValid()&&u.scheme()=="https"&&!u.host().isEmpty();}
qint64 timestamp(QVariant v){if(v.metaType().id()==QMetaType::QString){auto t=QDateTime::fromString(v.toString(),Qt::ISODate);return t.isValid()&&t.timeSpec()!=Qt::LocalTime?t.toSecsSinceEpoch():0;}bool ok=false;auto n=v.toLongLong(&ok);return ok&&n>0&&n<4102444800LL?n:0;}
}
Brief::Brief(Market*m,QObject*p):QObject(p),market(m){
 storage=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/brief-import.json";
 message="按更新取得財經新聞";
 load();rankNews();
 connect(&feed,&NewsFeed::progress,this,[this](QString s){message=s;emit changed();});
 connect(&feed,&NewsFeed::completed,this,[this](QVariantList items,QString report){fetching=false;if(!items.isEmpty())headlines=items;else report+="｜保留既有新聞";message=report;rankNews();publish();emit changed();});
 connect(market,&Market::changed,this,[this]{
  if(market->busy()){wasBusy=true;return;}
  if(!wasBusy)return;wasBusy=false;if(!market->loaded())return;
  QVariantList rows;auto quotes=market->roundQuotes();
  for(const auto&s:syms){auto q=quotes.value(s).toMap();bool ok=false;double pct=q.value("pct").toDouble(&ok);
   bool ready=ok&&std::isfinite(pct)&&s!="TAIFEX_NIGHT"&&s!="DX-Y.NYB"&&market->usQuoteReady(q)&&!q.value("close_unconfirmed").toBool();
   QVariantMap row{{"ready",ready},{"symbol",s}};if(ready)row["pct"]=pct;rows<<row;
  }
  cachedMarket={{"market",rows},{"updated",QDateTime::currentDateTime().toString("yyyy/MM/dd HH:mm")}};
  rankNews();publish();emit changed();
 });
 routeTimer.setInterval(1000);connect(&routeTimer,&QTimer::timeout,this,&Brief::pollRoute);routeTimer.start();
}
void Brief::refreshNews(){if(fetching)return;fetching=true;emit changed();feed.refresh();}
void Brief::load(){QFile file(storage);if(!file.open(QIODevice::ReadOnly))return;auto obj=QJsonDocument::fromJson(file.readAll()).toVariant().toMap();headlines=obj.value("news").toList();words=obj.value("vocab").toList();cachedMarket=obj.value("cachedMarket").toMap();}
void Brief::save(){QDir().mkpath(QFileInfo(storage).absolutePath());QSaveFile file(storage);if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument::fromVariant(QVariantMap{{"news",headlines},{"vocab",words},{"cachedMarket",cachedMarket}}).toJson(QJsonDocument::Compact));file.commit();}}
bool Brief::importJson(QString input){QJsonParseError err;auto doc=QJsonDocument::fromJson(input.toUtf8(),&err);if(err.error!=QJsonParseError::NoError||!doc.isObject()){message="JSON 格式錯誤";emit changed();return false;}
 auto obj=doc.object();if((!obj.contains("news")&&!obj.contains("vocab"))||(obj.contains("news")&&!obj.value("news").isArray())||(obj.contains("vocab")&&!obj.value("vocab").isArray())){message="需要 news 或 vocab 陣列";emit changed();return false;}
 if(obj.contains("news")){QVariantList v;for(auto x:obj.value("news").toArray()){auto n=x.toObject().toVariantMap();if(n.value("title").toString().trimmed().isEmpty()||!webUrl(n.value("url").toString()))continue;v<<n;}headlines=v;}
 if(obj.contains("vocab")){QVariantList v;for(auto x:obj.value("vocab").toArray()){auto w=x.toObject().toVariantMap();if(!w.value("word").toString().trimmed().isEmpty())v<<w;}words=v;}
 rankNews();publish();message=QString("測試匯入：新聞 %1 則／單字 %2 筆（非原有 SQLite）").arg(headlines.size()).arg(words.size());emit changed();return true;}
void Brief::rankNews(){std::vector<morning::Headline> n;std::map<std::string,morning::Quote> q;
 QSet<QString> cash;for(auto p:market->pages()){auto page=p.toList();if(page.value(2).toString()!="close")continue;for(auto i:page.value(3).toList())cash.insert(i.toList().value(1).toString());}
 auto quotes=market->roundQuotes();for(auto i=quotes.cbegin();i!=quotes.cend();++i){auto a=i.value().toMap();bool ok=false;double pct=a.value("pct").toDouble(&ok);bool ready=ok&&std::isfinite(pct)&&cash.contains(i.key())&&market->usQuoteReady(a)&&!a.value("close_unconfirmed").toBool();q[i.key().toStdString()]={pct,ready};}
 for(auto x:headlines){auto h=x.toMap();n.push_back({h.value("title").toString().toStdString(),h.value("source").toString().toStdString(),h.value("url").toString().toStdString(),timestamp(h.value("published"))});}
 ranked.clear();for(auto&r:morning::rank(n,q,QDateTime::currentSecsSinceEpoch())){QStringList links;for(auto&l:r.links)links<<QString::fromStdString(l.symbol)+(l.hasQuote?QString(" %1%").arg(l.pct,0,'f',2):" 待核");ranked<<QVariantMap{{"title",QString::fromStdString(r.news.title)},{"source",QString::fromStdString(r.news.source)},{"url",QString::fromStdString(r.news.url)},{"published",r.news.published>0?QDateTime::fromSecsSinceEpoch(r.news.published).toLocalTime().toString("MM/dd HH:mm"):"時間待核"},{"links",links.join("｜")},{"score",r.score}};}}
void Brief::publish(){save();
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();auto data=cachedMarket;data["vocab"]=words;if(!ranked.isEmpty())data["news"]=ranked.first();auto j=QJniObject::fromString(QString::fromUtf8(QJsonDocument::fromVariant(data).toJson(QJsonDocument::Compact)));QJniObject::callStaticMethod<void>("org/fred/morningbrief/WidgetCache","publish","(Landroid/content/Context;Ljava/lang/String;)V",c.object<jobject>(),j.object<jstring>());
#endif
}
void Brief::openUrl(QString s){if(webUrl(s))QDesktopServices::openUrl(QUrl(s));}
void Brief::speak(QString word){
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();auto j=QJniObject::fromString(word);QJniObject::callStaticMethod<void>("org/fred/morningbrief/BriefActivity","speak","(Landroid/content/Context;Ljava/lang/String;)V",c.object<jobject>(),j.object<jstring>());
#else
 Q_UNUSED(word);
#endif
}
void Brief::pollRoute(){
#ifdef Q_OS_ANDROID
 if(QGuiApplication::applicationState()!=Qt::ApplicationActive)return;
 auto c=QNativeInterface::QAndroidApplication::context();auto s=QJniObject::callStaticObjectMethod("org/fred/morningbrief/BriefActivity","takeRoute","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();if(!s.isEmpty()){pendingRoute=s;emit routeChanged();}
#endif
}
