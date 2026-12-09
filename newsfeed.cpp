#include "newsfeed.h"
#include <QTextDocumentFragment>
#include <QUrlQuery>
#include <QTimeZone>
#include <algorithm>
namespace {
struct Source{const char* name;const char* endpoint;const char* category;int weight;bool search;};
const Source sources[]={
 {"Federal Reserve","https://www.federalreserve.gov/feeds/press_all.xml","總體政策",100,false},
 {"BLS","https://www.bls.gov/feed/bls_latest.rss","總體政策",98,false},
 {"SEC 8-K","https://www.sec.gov/cgi-bin/browse-edgar?action=getcurrent&type=8-K&company=&dateb=&owner=include&start=0&count=100&output=atom","其他",99,false},
 {"Yahoo Finance","https://finance.yahoo.com/topic/stock-market-news/","其他",97,false},
 {"Investing.com Economy","https://www.investing.com/rss/news_14.rss","總體政策",95,false},
 {"CNBC Markets","https://www.cnbc.com/id/100003114/device/rss/rss.html","其他",86,false},
 {"CNBC Technology","https://www.cnbc.com/id/19854910/device/rss/rss.html","AI晶片",82,false},
 {"MarketWatch","https://feeds.marketwatch.com/marketwatch/topstories/","其他",80,false},
 {"Nasdaq Stocks","https://www.nasdaq.com/feed/rssoutbound?category=Stocks","其他",78,false},
 {"NVIDIA Newsroom","https://nvidianews.nvidia.com/rss.xml","AI晶片",92,false},
 {"AMD Investor Relations","https://ir.amd.com/rss/news-releases.xml","AI晶片",92,false},
 {"Micron Investor Relations","https://investors.micron.com/rss/news-releases.xml","記憶體",90,false},
 {"Broadcom Investor Relations","https://investors.broadcom.com/rss/news-releases.xml","網通CPO",90,false},
 {"Supermicro Investor Relations","https://ir.supermicro.com/rss/news-releases.xml","AI伺服器",88,false},
 {"Investing.com Stocks","https://www.investing.com/rss/news_25.rss","其他",62,false}
};
int hits(const QString&s,const char* terms){int n=0;for(auto t:QString::fromUtf8(terms).split('|'))if(s.contains(t))++n;return n;}
bool restricted(QString s){return hits(s.toLower(),"digitimes|barron|wall street journal|wsj|bloomberg|financial times|ft.com|the information|seeking alpha|motley fool|simply wall st|investor's business daily")>0;}
bool relevant(QString title,QString summary,QString source){
 const auto s=" "+(title+" "+summary+" "+source).toLower()+" ";
 if(hits(s,"auction|sotheby|christie|jacket|fashion|celebrity|wedding|vacation|mansion|philanthropic|charity|memorabilia|red carpet|lifestyle|sports car|how to|opinion:|best stocks to buy|what to watch today|morning brief|podcast|interview with|profile of"))return false;
 const int c=hits(s,"nvidia|advanced micro devices| amd |broadcom|micron|taiwan semiconductor|tsmc|asml|dell|super micro|supermicro|hewlett packard enterprise| hpe |vertiv|arista|marvell|apple|qualcomm|intel|arm holdings|applied materials|lam research|kla corp|synopsys|cadence|microsoft|alphabet|google|amazon|meta platforms| meta |oracle|tesla|cisco|snowflake|coreweave|palantir|sk hynix|samsung electronics|western digital|sandisk|seagate");
 const int t=hits(s,"artificial intelligence| ai |semiconductor|chip|gpu|cpu|accelerator|data center|datacenter|server|liquid cooling|memory|dram|nand|hbm|foundry|wafer|2nm|3nm|advanced packaging|cowos|optical|ethernet|networking|cpo|export control|export controls|tariff|federal reserve|fomc|inflation|cpi|pce|treasury yield|interest rate|rate cut|rate hike|supply chain|shipment");
 const int m=hits(s,"stock|stocks|share|shares|market|nasdaq|s&p 500|dow jones|futures|earnings|revenue|sales|profit|loss|guidance|forecast|outlook|gross margin|eps|cash flow|dividend|buyback|valuation|price target|analyst|upgrade|downgrade|investor|ipo|acquisition|merger|deal|contract|orders|backlog|capital expenditure|capex|demand|supply|pricing|shipment|production|factory|fab|export control|export controls|tariff|interest rate|treasury yield|inflation|cpi|pce|federal reserve|fomc|rate cut|rate hike");
 const int k=hits(s,"earnings|guidance|forecast|outlook|beat|miss|raises guidance|cuts guidance|lowered guidance|raised guidance|revenue|eps|gross margin|profit warning|acquisition|merger|takeover|buyout|spin-off|spinoff|ipo|secondary offering|buyback|dividend|upgrade|downgrade|price target|federal reserve|fomc|rate cut|rate hike|interest rate|cpi|pce|inflation|treasury yield|bond yield|tariff|export control|export controls|chip ban|sanctions|antitrust|lawsuit|sec filing|8-k|form 8-k|restructuring|layoffs|workforce reduction|orders|backlog|capex|capital expenditure|shortage|oversupply|pricing power");
 if(hits(s,"federal reserve|fed |bls|bureau of labor|sec 8-k|securities and exchange|treasury department|white house"))return k||m||t;
 if(!k)return false;if(s.contains("yahoo finance")||s.contains("finance.yahoo.com"))return c||t||m;
 return c?(m||t):(k>=2||(t&&m));
}
QString plain(QString s){return QTextDocumentFragment::fromHtml(s).toPlainText().simplified();}
QString unwrap(QString s){for(int i=0;i<4;i++){QUrlQuery q{QUrl(s)};QString v;for(auto key:{"url","u","target","redirect","redirect_uri","redir","r","ru","dest","destination"}){v=q.queryItemValue(key,QUrl::FullyDecoded);if(!v.isEmpty())break;}if(!v.startsWith("https://")||v==s)break;s=v;}return s;}
qint64 date(QString s){
 s=s.trimmed();
 // RSS RFC822 commonly spells UTC as GMT; parse explicit offsets independently of Qt's locale.
 static const QRegularExpression r(R"(^(?:[A-Za-z]{3},?\s+)?(\d{1,2})\s+([A-Za-z]{3})\s+(\d{4})\s+(\d{2}):(\d{2})(?::(\d{2}))?\s+(GMT|UTC|UT|Z|[+-]\d{2}:?\d{2}|EST|EDT|CST|CDT|MST|MDT|PST|PDT)$)",QRegularExpression::CaseInsensitiveOption);
 auto m=r.match(s);if(m.hasMatch()){
  const QStringList months={"jan","feb","mar","apr","may","jun","jul","aug","sep","oct","nov","dec"};
  QDate day(m.captured(3).toInt(),months.indexOf(m.captured(2).toLower())+1,m.captured(1).toInt());
  QTime time(m.captured(4).toInt(),m.captured(5).toInt(),m.captured(6).toInt());
  if(!day.isValid()||!time.isValid())return 0;
  auto zone=m.captured(7).toUpper();int offset=0;
  if(zone.startsWith("+")||zone.startsWith("-")){auto digits=zone.mid(1).remove(':');int h=digits.left(2).toInt(),min=digits.right(2).toInt();if(h>23||min>59)return 0;offset=(h*60+min)*60*(zone.startsWith("-")?-1:1);}
  else {const QMap<QString,int> named={{"EST",-5},{"EDT",-4},{"CST",-6},{"CDT",-5},{"MST",-7},{"MDT",-6},{"PST",-8},{"PDT",-7}};offset=named.value(zone,0)*3600;}
  return QDateTime(day,time,QTimeZone::utc()).toSecsSinceEpoch()-offset;
 }
 auto d=QDateTime::fromString(s,Qt::ISODate);if(!d.isValid()||d.timeSpec()==Qt::LocalTime)return 0;return d.toSecsSinceEpoch();
}
QString key(QString s){return s.toLower().remove(QRegularExpression("[^a-z0-9\\p{L}]+"));}
QStringList urls(QString query){QUrl b("https://www.bing.com/news/search"),g("https://news.google.com/rss/search");QUrlQuery bq,gq;gq.addQueryItem("q",query);gq.addQueryItem("hl","en-US");gq.addQueryItem("gl","US");gq.addQueryItem("ceid","US:en");query.remove(" when:3d");bq.addQueryItem("q",query);bq.addQueryItem("format","RSS");bq.addQueryItem("setlang","en-us");b.setQuery(bq);g.setQuery(gq);return {b.toString(QUrl::FullyEncoded),g.toString(QUrl::FullyEncoded)};}

// Archived FinanceEnglishReader Qt6 v1.1.6 Services.cpp:
// extractYahooListingCandidates / collectYahooListingJson, one original listing.
// Only retain actual article URLs and titles, never create a title or timestamp from a slug.
QUrl yahooArticleUrl(QString value,const QUrl& base){
 value=value.trimmed();value.replace("&amp;","&");value.replace("\\/","/");
 QUrl u=base.resolved(QUrl(value));auto h=u.host().toLower();
 if(u.scheme()!="https"||!(h=="finance.yahoo.com"||h.endsWith(".finance.yahoo.com"))||!u.path().contains("/news/")||!u.path().endsWith(".html",Qt::CaseInsensitive)||!u.userInfo().isEmpty())return {};
 u.setQuery(QString());u.setFragment(QString());return u;
}
QString listingUrlValue(QJsonValue v){
 if(v.isString())return v.toString();if(v.isObject())for(auto k:{"url","href","canonicalUrl","canonicalURL","clickThroughUrl"}){auto s=listingUrlValue(v.toObject().value(k));if(!s.isEmpty())return s;}return {};
}
qint64 listingDate(QJsonObject o){
 for(auto k:{"providerPublishTime","publishTime","publishedAt","datePublished","pubDate","publishedDate","published_time"}){auto v=o.value(k);if(v.isDouble()){auto t=qint64(v.toDouble());if(t>4102444800LL)t/=1000;if(t>946684800&&t<4102444800LL)return t;}else if(v.isString()){auto t=date(v.toString());if(t>0)return t;}}
 return 0;
}
void collectYahooListingJson(const QJsonValue&v,const QUrl&base,QMap<QString,QVariantMap>&rows,int depth=0){
 if(depth>45||rows.size()>=200)return;
 if(v.isArray()){for(auto x:v.toArray())collectYahooListingJson(x,base,rows,depth+1);return;}
 if(!v.isObject())return;
 auto o=v.toObject();QString title;
 for(auto k:{"title","headline","name","displayName"}){auto t=plain(o.value(k).toString());if(t.size()>=12){title=t;break;}}
 QUrl link;for(auto k:{"link","url","canonicalUrl","canonicalURL","clickThroughUrl"}){auto u=yahooArticleUrl(listingUrlValue(o.value(k)),base);if(!u.isEmpty()){link=u;break;}}
 if(!title.isEmpty()&&!link.isEmpty()&&relevant(title,"","Yahoo Finance")){
  auto url=link.toString(QUrl::FullyEncoded);auto t=listingDate(o);
  auto prior=rows.value(url);
  if(prior.isEmpty()||(t>0&&prior.value("published").toLongLong()==0))rows[url]=QVariantMap{{"title",title},{"url",url},{"source","Yahoo Finance"},{"published",t},{"category","其他"},{"summary",""}};
 }
 for(auto it=o.begin();it!=o.end();++it)if(it.value().isObject()||it.value().isArray())collectYahooListingJson(it.value(),base,rows,depth+1);
}
QVariantList parseYahooListing(const QByteArray&data,const QUrl&base,int limit){
 QMap<QString,QVariantMap> rows;QString page=QString::fromUtf8(data);
 // Same response: archived JSON and SSR anchor parsing; no additional HTTP request.
 auto si=QRegularExpression("<script[^>]*(?:type=[\"']application/(?:ld\\+json|json)[\"']|id=[\"']__NEXT_DATA__[\"'])[^>]*>(.*?)</script\\s*>",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(page);
 while(si.hasNext()){auto raw=si.next().captured(1).trimmed();auto d=QJsonDocument::fromJson(raw.toUtf8());if(d.isArray())collectYahooListingJson(d.array(),base,rows);else if(d.isObject())collectYahooListingJson(d.object(),base,rows);}
 auto ai=QRegularExpression("<a\\b([^>]*)href=[\"']([^\"']+)[\"']([^>]*)>(.*?)</a\\s*>",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(page);
 while(ai.hasNext()&&rows.size()<200){
  auto m=ai.next();auto u=yahooArticleUrl(m.captured(2),base);if(u.isEmpty())continue;
  auto url=u.toString(QUrl::FullyEncoded);if(rows.contains(url))continue;
  QString title=plain(m.captured(4));auto hint=QRegularExpression(R"((?:aria-label|title)=["']([^"']+)["'])",QRegularExpression::CaseInsensitiveOption).match(m.captured(1)+" "+m.captured(3));
  if(hint.hasMatch())title=plain(hint.captured(1));
  if(title.size()<12||!relevant(title,"","Yahoo Finance"))continue;
  rows[url]=QVariantMap{{"title",title},{"url",url},{"source","Yahoo Finance"},{"published",qint64(0)},{"category","其他"},{"summary",""}};
 }
 QVariantList out;for(auto row:rows)out<<row;
 std::stable_sort(out.begin(),out.end(),[](auto a,auto b){return a.toMap().value("published").toLongLong()>b.toMap().value("published").toLongLong();});
 return out.mid(0,qMax(0,limit));
}
int originalLinkQuality(const QString& s){auto h=QUrl(s).host().toLower();return h=="news.google.com"||h=="bing.com"||h.endsWith(".bing.com")?0:1;}

}
QVariantList NewsFeed::parse(QByteArray data,QString source,QString category,bool search,int limit){
 QXmlStreamReader x(data);QVariantList out;int seen=0;
 while(!x.atEnd()&&out.size()<limit){x.readNext();if(!x.isStartElement()||(x.name()!=QStringLiteral("item")&&x.name()!=QStringLiteral("entry")))continue;
  if(!search&&++seen>limit)break;
  QString title,link,summary,published,publisher;
  while(x.readNextStartElement()){
   const auto n=x.name().toString().toLower();
   if(n=="title")title=plain(x.readElementText(QXmlStreamReader::IncludeChildElements));
   else if(n=="link"){auto href=x.attributes().value("href").toString(),rel=x.attributes().value("rel").toString();auto raw=x.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();if(link.isEmpty()&&(rel.isEmpty()||rel=="alternate"))link=href.isEmpty()?raw:href;}
   else if(n=="description"||n=="summary"){auto s=plain(x.readElementText(QXmlStreamReader::IncludeChildElements));if(summary.isEmpty())summary=s;}
   else if(n=="pubdate"||n=="published"||n=="updated"||n=="date"){auto s=x.readElementText(QXmlStreamReader::IncludeChildElements);if(published.isEmpty()||n=="published"||n=="pubdate")published=s;}
   else if(n=="source")publisher=plain(x.readElementText(QXmlStreamReader::IncludeChildElements));
   else x.skipCurrentElement();
  }
  link=unwrap(link);QUrl u(link);if(title.isEmpty()||u.scheme()!="https"||u.host().isEmpty()||restricted(publisher+" "+link))continue;
  if(source=="Investing.com Stocks"||source=="Investing.com Economy"){
   const auto host=u.host().toLower();
   if(!(host=="investing.com"||host.endsWith(".investing.com"))||!u.userInfo().isEmpty()||!u.path().startsWith("/news/")||!QRegularExpression("-[0-9]+/?$").match(u.path()).hasMatch())continue;
   u.setQuery(QString());u.setFragment(QString());link=u.toString(QUrl::FullyEncoded);
  }
  QString actual=search&&!source.contains("Yahoo Finance")&&!publisher.isEmpty()?publisher:source;
  if(!relevant(title,summary,actual))continue;
  out<<QVariantMap{{"title",title},{"url",link},{"source",actual},{"published",date(published)},{"category",category},{"summary",summary}};
 }
 if(x.hasError())return {};return out;
}
void NewsFeed::refresh(){if(busy)return;busy=true;jobs.clear();collected.clear();active=next=ok=failed=0;
 QList<Source> sorted;for(auto s:sources)sorted<<s;std::stable_sort(sorted.begin(),sorted.end(),[](auto a,auto b){return a.weight>b.weight;});
 for(auto s:sorted){Job j;j.name=QString::fromUtf8(s.name);j.category=QString::fromUtf8(s.category);j.search=s.search;j.yahooListing=j.name=="Yahoo Finance";j.urls=s.search?urls(QString::fromUtf8(s.endpoint)):QStringList{QString::fromUtf8(s.endpoint)};jobs<<j;}
 emit progress("新聞更新中｜原有15個來源");pump();}
void NewsFeed::pump(){while(active<6&&next<jobs.size()){++active;request(jobs.at(next++));}if(active==0&&next>=jobs.size()){
  busy=false;QVariantList a;for(auto v:collected)a<<v;
  std::sort(a.begin(),a.end(),[](auto a,auto b){auto x=a.toMap(),y=b.toMap();auto tx=x.value("published").toLongLong(),ty=y.value("published").toLongLong();return tx!=ty?tx>ty:x.value("title").toString()<y.value("title").toString();});
  emit completed(a,QString("新聞來源 %1/15｜失敗 %2｜%3 則").arg(ok).arg(failed).arg(a.size()));
 }}
void NewsFeed::request(Job j){QNetworkRequest req{QUrl(j.urls.at(j.index))};req.setTransferTimeout(6000);req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
 req.setRawHeader("User-Agent","Mozilla/5.0 (Linux; Android 13) AppleWebKit/537.36 Chrome/122 Mobile Safari/537.36 FinanceEnglishReader/4.9.6");req.setRawHeader("Accept","application/rss+xml,application/xml,text/xml;q=0.9,text/html;q=0.6,*/*;q=0.4");req.setRawHeader("Accept-Language","en-US,en;q=0.9");if(j.yahooListing){req.setRawHeader("Referer","https://finance.yahoo.com/");req.setRawHeader("Accept","text/html,application/json,*/*;q=0.8");req.setRawHeader("Accept-Encoding","identity");}
 auto*r=net.get(req);auto* timer=new QTimer(r);timer->setSingleShot(true);connect(timer,&QTimer::timeout,r,&QNetworkReply::abort);timer->start(7000);
 connect(r,&QNetworkReply::readyRead,r,[r]{if(r->bytesAvailable()>8000000)r->abort();});
 connect(r,&QNetworkReply::finished,this,[this,r,j]()mutable{
  auto data=r->readAll();bool valid=r->error()==QNetworkReply::NoError&&data.size()<=8000000;QVariantList list;
  if(valid&&j.yahooListing){list=parseYahooListing(data,r->url(),24-j.count);valid=!list.isEmpty();}
  else if(valid){QXmlStreamReader probe(data);valid=probe.readNextStartElement()&&(probe.name()=="rss"||probe.name()=="feed"||probe.name()=="RDF");if(valid)list=parse(data,j.name,j.category,j.search,24-j.count);}
  if(valid){j.good=true;for(auto v:list){auto n=v.toMap();auto k=key(n.value("title").toString());if(k.isEmpty())continue;if(!collected.contains(k)){collected.insert(k,n);++j.count;}else{auto old=collected.value(k);int a=originalLinkQuality(n.value("url").toString()),b=originalLinkQuality(old.value("url").toString());if(a>b||(a==b&&n.value("published").toLongLong()>old.value("published").toLongLong()))collected[k]=n;}}}
  r->deleteLater();++j.index;if(j.index<j.urls.size()&&j.count<24)request(j);else done(j);
 });}
void NewsFeed::done(Job j){--active;if(j.good)++ok;else ++failed;emit progress(QString("新聞更新中 %1/15").arg(ok+failed));pump();}
bool NewsFeed::selfTest(){
 auto rss=QByteArray(R"(<rss><channel><item><title>Nvidia raises earnings guidance</title><link>https://example.com/nvda</link><pubDate>Tue, 08 Dec 2026 20:00:00 GMT</pubDate></item><item><title>Celebrity wedding</title><link>https://example.com/life</link></item></channel></rss>)");
 auto a=parse(rss,"CNBC Markets","其他",false);const auto expected=QDateTime(QDate(2026,12,8),QTime(20,0),QTimeZone::utc()).toSecsSinceEpoch();if(a.size()!=1||a[0].toMap().value("published").toLongLong()!=expected){qWarning()<<"RSS fixture failed"<<a<<"GMT timestamp"<<date("Tue, 08 Dec 2026 20:00:00 GMT")<<"expected"<<expected;return false;}if(date("Tue, 08 Dec 2026 15:00:00 -0500")!=expected||date("2026-12-08T20:00:00")!=0){qWarning()<<"timezone fixture failed";return false;}
 auto atom=QByteArray(R"(<feed xmlns="http://www.w3.org/2005/Atom"><entry><title>Federal Reserve rate decision</title><link href="https://example.com/fed"/><updated>2026-12-08T20:00:00Z</updated></entry></feed>)");
 auto b=parse(atom,"Federal Reserve","總體政策",false);if(b.size()!=1||b[0].toMap().value("published").toLongLong()!=expected){qWarning()<<"Atom fixture failed"<<b;return false;}auto listing=QByteArray(R"HTML(<html><a href="/news/nvidia-earnings-guidance-123456.html" aria-label="Nvidia raises earnings guidance">Read more</a><a href="https://evil.example/news/incorrect.html">Nvidia earnings forecast</a><script type="application/ld+json">{"headline":"Nvidia raises earnings guidance","url":"https://finance.yahoo.com/news/nvidia-earnings-guidance-123456.html","datePublished":"2026-12-08T20:00:00Z"}</script></html>)HTML");
 auto y=parseYahooListing(listing,QUrl("https://finance.yahoo.com/topic/stock-market-news/"),24);if(y.size()!=1||y[0].toMap().value("published").toLongLong()!=expected||!y[0].toMap().value("url").toString().startsWith("https://finance.yahoo.com/news/")){qWarning()<<"Yahoo direct listing fixture failed"<<y;return false;}
 auto unknown=parseYahooListing(QByteArray(R"HTML(<a href="/news/nvidia-earnings-guidance-123456.html" aria-label="Nvidia raises earnings guidance">Read more</a>)HTML"),QUrl("https://finance.yahoo.com/topic/stock-market-news/"),24);
 if(unknown.size()!=1||unknown[0].toMap().value("published").toLongLong()!=0){qWarning()<<"Yahoo undated fixture failed";return false;}
 auto investing=QByteArray(R"XML(<rss><channel><item><title>Nvidia raises earnings guidance</title><link>https://www.investing.com/news/stock-market-news/nvidia-guidance-12345?utm_source=rss</link><pubDate>Tue, 08 Dec 2026 20:00:00 GMT</pubDate></item><item><title>Nvidia cuts earnings guidance</title><link>https://news.google.com/rss/articles/CBMiABC</link></item><item><title>Nvidia revenue forecast</title><link>https://www.investing.com/redirect/12345</link></item></channel></rss>)XML");
 auto inv=parse(investing,"Investing.com Stocks","其他",false,24);if(parse(investing,"Investing.com Economy","總體政策",false,24).size()!=1){qWarning()<<"Economy RSS direct link fixture failed";return false;}
 if(inv.size()!=1||inv[0].toMap().value("url").toString()!="https://www.investing.com/news/stock-market-news/nvidia-guidance-12345"){qWarning()<<"Investing direct RSS fixture failed"<<inv;return false;}
 qInfo()<<"PASS RSS, Atom, Yahoo listing, Investing direct URL validation, timezone, relevance fixtures";return true;
}
