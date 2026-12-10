#include "brief.h"
#include "src/marketnews.h"
#include <QDesktopServices>
#include <QGuiApplication>
#include <cmath>
#include <QTextDocumentFragment>
#include <QUrlQuery>
#include <algorithm>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif
namespace {
const QStringList syms={"^SOX","^IXIC","^DJI","^GSPC"};
bool webUrl(const QString&s){QUrl u(s);return u.isValid()&&u.scheme()=="https"&&!u.host().isEmpty();}
qint64 timestamp(QVariant v){if(v.metaType().id()==QMetaType::QString){auto t=QDateTime::fromString(v.toString(),Qt::ISODate);return t.isValid()&&t.timeSpec()!=Qt::LocalTime?t.toSecsSinceEpoch():0;}bool ok=false;auto n=v.toLongLong(&ok);return ok&&n>0&&n<4102444800LL?n:0;}

QString tidyTitle(QString t){
 t=QTextDocumentFragment::fromHtml(t).toPlainText().simplified();
 static const QRegularExpression tail(R"(\s*[-|–—:]\s*(Yahoo Finance|Reuters|Google News|CNBC(?: Markets| Technology)?|Investing\.com|MarketWatch|Nasdaq|Bing News|AP News|The Associated Press)\s*$)",QRegularExpression::CaseInsensitiveOption);
 QString prev;do{prev=t;t.remove(tail);t=t.trimmed();}while(t!=prev);return t;
}
QString titleKey(QString t){t=tidyTitle(t).toLower();t.remove(QRegularExpression("['’‘]"));t.replace(QRegularExpression("[^\\p{L}0-9]+")," ");return t.simplified();}
QString canonicalKey(QString s){QUrl u(s);if(!u.isValid()||u.host().isEmpty())return {};u.setFragment(QString());QUrlQuery query(u),q;auto items=query.queryItems(QUrl::FullyDecoded);std::sort(items.begin(),items.end());for(auto p:items){auto k=p.first.toLower();if(!k.startsWith("utm_")&&k!="gclid"&&k!="fbclid"&&k!="guccounter"&&k!="ocid")q.addQueryItem(p.first,p.second);}u.setQuery(q);return u.toString(QUrl::FullyEncoded);}
int directness(QString s){auto h=QUrl(s).host().toLower();if(h=="news.google.com"||h=="bing.com"||h.endsWith(".bing.com"))return 0;return 1;}
QVariantList uniqueHeadlines(QVariantList rows){
 QVariantList out;QHash<QString,int> titles,urls;
 for(auto item:rows){auto h=item.toMap();auto t=tidyTitle(h.value("title").toString());if(t.isEmpty())continue;h["title"]=t;
  auto tk=titleKey(t),uk=canonicalKey(h.value("url").toString());int i=!tk.isEmpty()&&titles.contains(tk)?titles.value(tk):!uk.isEmpty()&&urls.contains(uk)?urls.value(uk):-1;
  if(i<0){i=out.size();out<<h;}else{auto old=out[i].toMap();auto a=directness(h.value("url").toString()),b=directness(old.value("url").toString());if(a>b||(a==b&&timestamp(h.value("published"))>timestamp(old.value("published"))))out[i]=h;}
  if(!tk.isEmpty())titles[tk]=i;if(!uk.isEmpty())urls[uk]=i;
 }return out;
}

}
Brief::Brief(Market*m,QObject*p):QObject(p),market(m){
 storage=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/brief-import.json";
 message="按更新取得財經新聞";
 load();rankNews();
 connect(&feed,&NewsFeed::progress,this,[this](QString s){message=s;emit changed();});
 connect(&feed,&NewsFeed::completed,this,[this](QVariantList items,QString report){fetching=false;if(!items.isEmpty())headlines=items;else report+="｜保留既有新聞";message=report;rankNews();publish();emit changed();});
 connect(market,&Market::changed,this,[this]{
  if(market->busy())wasBusy=true;else if(!wasBusy)return;
  if(!market->busy()&&!market->loaded()){wasBusy=false;return;}
  const bool running=market->busy();const QString target=market->usQuoteTarget();
  QVariantList rows;auto quotes=market->roundQuotes();int readyCount=0;
  for(const auto&s:syms){auto q=quotes.value(s).toMap();bool ok=false;double pct=q.value("pct").toDouble(&ok);
   // Widget uses the same dated quote eligibility as the main market page.
   bool ready=ok&&std::isfinite(pct)&&market->usQuoteReady(q);
   QVariantMap row{{"ready",ready},{"symbol",s}};if(ready){row["pct"]=pct;row["date"]=q.value("date");row["reference"]=q.value("close_unconfirmed").toBool()||!q.value("daily_close").toBool();row["source"]=q.value("source");row["price"]=q.value("price");row["marketEpoch"]=q.value("market_ts").toLongLong()*1000;row["dailyClose"]=q.value("daily_close");++readyCount;}rows<<row;
  }
  const bool valuesChanged=cachedMarket.value("market").toList()!=rows;
  const bool stateChanged=cachedMarket.value("refreshing").toBool()!=running||cachedMarket.value("quoteDate").toString()!=target;
  if(valuesChanged||stateChanged){
   cachedMarket["market"]=rows;cachedMarket["quoteDate"]=target;cachedMarket["refreshing"]=running;cachedMarket["readyCount"]=readyCount;cachedMarket["attemptEpoch"]=QDateTime::currentMSecsSinceEpoch();
   if(valuesChanged&&readyCount>0){cachedMarket["updated"]=QDateTime::currentDateTime().toString("MM/dd HH:mm");cachedMarket["updatedEpoch"]=QDateTime::currentMSecsSinceEpoch();}
   else if(readyCount==0){cachedMarket.remove("updated");cachedMarket.remove("updatedEpoch");}
   publish();
  }
  if(!running){wasBusy=false;rankNews();publish();emit changed();}
 });
 routeTimer.setInterval(1000);connect(&routeTimer,&QTimer::timeout,this,&Brief::pollRoute);routeTimer.start();
 QTimer::singleShot(0,this,[this]{publish();});
}
void Brief::refreshNews(){if(fetching)return;fetching=true;emit changed();feed.refresh();}
void Brief::load(){QFile file(storage);if(!file.open(QIODevice::ReadOnly))return;auto obj=QJsonDocument::fromJson(file.readAll()).toVariant().toMap();headlines=obj.value("news").toList();
 // Drop obsolete Investing.com search redirects from older APK caches.
 for(qsizetype i=headlines.size();i>0;--i){const auto row=headlines[i-1].toMap();if(!row.value("source").toString().contains("Investing.com",Qt::CaseInsensitive))continue;QUrl u(row.value("url").toString());auto host=u.host().toLower();if(u.scheme()!="https"||!(host=="investing.com"||host.endsWith(".investing.com"))||!u.userInfo().isEmpty()||!u.path().startsWith("/news/")||!QRegularExpression("-[0-9]+/?$").match(u.path()).hasMatch())headlines.removeAt(i-1);}
// Old Reuters search entries point to an endpoint that requires authentication.
 for(qsizetype i=headlines.size();i>0;--i){auto row=headlines[i-1].toMap();auto src=row.value("source").toString();auto host=QUrl(row.value("url").toString()).host().toLower();if(src.compare("Reuters",Qt::CaseInsensitive)==0||src.compare("Reuters Markets",Qt::CaseInsensitive)==0||host=="reuters.com"||host.endsWith(".reuters.com"))headlines.removeAt(i-1);}
 cachedMarket=obj.value("cachedMarket").toMap();cachedMarket["refreshing"]=false;}
void Brief::save(){QDir().mkpath(QFileInfo(storage).absolutePath());QSaveFile file(storage);if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument::fromVariant(QVariantMap{{"news",headlines},{"cachedMarket",cachedMarket}}).toJson(QJsonDocument::Compact));file.commit();}}
void Brief::rankNews(){std::vector<morning::Headline> n;std::map<std::string,morning::Quote> q;
 QSet<QString> cash;for(auto p:market->pages()){auto page=p.toList();if(page.value(2).toString()!="close")continue;for(auto i:page.value(3).toList())cash.insert(i.toList().value(1).toString());}
 auto quotes=market->roundQuotes();for(auto i=quotes.cbegin();i!=quotes.cend();++i){auto a=i.value().toMap();bool ok=false;double pct=a.value("pct").toDouble(&ok);bool ready=ok&&std::isfinite(pct)&&cash.contains(i.key())&&market->usQuoteReady(a)&&!a.value("close_unconfirmed").toBool();q[i.key().toStdString()]={pct,ready};}
 for(auto x:uniqueHeadlines(headlines)){auto h=x.toMap();n.push_back({h.value("title").toString().toStdString(),h.value("source").toString().toStdString(),h.value("url").toString().toStdString(),timestamp(h.value("published"))});}
 ranked.clear();for(auto&r:morning::rank(n,q,QDateTime::currentSecsSinceEpoch())){QStringList links;for(auto&l:r.links)links<<QString::fromStdString(l.symbol)+(l.hasQuote?QString(" %1%").arg(l.pct,0,'f',2):" 待核");ranked<<QVariantMap{{"title",QString::fromStdString(r.news.title)},{"source",QString::fromStdString(r.news.source)},{"url",QString::fromStdString(r.news.url)},{"published",r.news.published>0?QDateTime::fromSecsSinceEpoch(r.news.published).toLocalTime().toString("MM/dd HH:mm"):"時間待核"},{"links",links.join("｜")},{"score",r.score}};}}
void Brief::setDbWords(QVariantList base,QVariantList pending,bool available){
 widgetDbWords=base;widgetPendingWords=pending;widgetDbAvailable=available;
 QSet<QString> seen;words.clear();for(const auto&list:{pending,base})for(auto item:list){auto key=item.toMap().value("word").toString().trimmed().toCaseFolded();if(!key.isEmpty()&&!seen.contains(key)){seen.insert(key);words<<item;}}
 widgetWordsDirty=true;publish();emit changed();
}
QString Brief::widgetInfo(){
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();return QJniObject::callStaticObjectMethod("org/fred/morningbrief/WidgetCache","info","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();
#else
 return "Widget 僅供 Android 桌面使用";
#endif
}
QString Brief::pinWidget(QString kind){
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();auto k=QJniObject::fromString(kind);
 return QJniObject::callStaticObjectMethod("org/fred/morningbrief/WidgetCache","pin","(Landroid/content/Context;Ljava/lang/String;)Ljava/lang/String;",c.object<jobject>(),k.object<jstring>()).toString();
#else
 Q_UNUSED(kind);return "僅供 Android 使用";
#endif
}
void Brief::syncWidgets(){
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();QJniObject::callStaticMethod<void>("org/fred/morningbrief/WidgetCache","syncNow","(Landroid/content/Context;)V",c.object<jobject>());
#endif
}
void Brief::publish(){save();
#ifdef Q_OS_ANDROID
 auto c=QNativeInterface::QAndroidApplication::context();auto data=cachedMarket;data["quoteDate"]=market->usQuoteTarget();if(widgetWordsDirty){data["vocabPending"]=widgetPendingWords;if(widgetDbAvailable)data["vocabBase"]=widgetDbWords;}if(!ranked.isEmpty()){data["news"]=ranked.first();data["newsList"]=ranked;}auto j=QJniObject::fromString(QString::fromUtf8(QJsonDocument::fromVariant(data).toJson(QJsonDocument::Compact)));QJniObject::callStaticMethod<void>("org/fred/morningbrief/WidgetCache","publish","(Landroid/content/Context;Ljava/lang/String;)V",c.object<jobject>(),j.object<jstring>());widgetWordsDirty=false;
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
 auto c=QNativeInterface::QAndroidApplication::context();auto s=QJniObject::callStaticObjectMethod("org/fred/morningbrief/BriefActivity","takeRoute","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();if(s=="refresh"){if(!market->busy())market->refresh();if(!fetching)refreshNews();}if(!s.isEmpty()){pendingRoute=s;emit routeChanged();}
#endif
}
