#pragma once
#include <QtCore>
#include <QtNetwork>
#include <QTextDocumentFragment>
#include <algorithm>
#include <functional>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif

// Taiwan news port from the original DaFuGui CNYES/Ustv fetchers.
// Separate network manager, state and cache: never touches English news/AI/market/SQLite.
class TaiwanNews : public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantList items READ items NOTIFY changed)
 Q_PROPERTY(bool busy READ busy NOTIFY changed)
 Q_PROPERTY(bool reading READ reading NOTIFY changed)
 Q_PROPERTY(bool articleBusy READ articleBusy NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString articleStatus READ articleStatus NOTIFY changed)
 Q_PROPERTY(QString title READ title NOTIFY changed)
 Q_PROPERTY(QString url READ url NOTIFY changed)
 Q_PROPERTY(QString source READ source NOTIFY changed)
 Q_PROPERTY(QString published READ published NOTIFY changed)
 Q_PROPERTY(QStringList paragraphs READ paragraphs NOTIFY changed)
 Q_PROPERTY(bool canSpeak READ canSpeak CONSTANT)
public:
 explicit TaiwanNews(QObject*p=nullptr):QObject(p){}
 QVariantList items()const{return rows;}
 bool busy()const{return remaining>0;}
 bool reading()const{return opened;}
 bool articleBusy()const{return loading;}
 QString status()const{return listMsg;}
 QString articleStatus()const{return bodyMsg;}
 QString title()const{return selected.value("title").toString();}
 QString url()const{return selected.value("url").toString();}
 QString source()const{return selected.value("source").toString();}
 QString published()const{return selected.value("timeText").toString();}
 QStringList paragraphs()const{return body;}
 bool canSpeak()const{
#ifdef Q_OS_ANDROID
 return true;
#else
 return false;
#endif
 }
 Q_INVOKABLE void refresh(){
  if(busy())return;
  remaining=2;listMsg="正在更新鉅亨、非凡…";report.clear();emit changed();
  fetch(QUrl("https://api.cnyes.com/media/api/v1/newslist/category/headline?limit=30&page=1"),true,[this](QByteArray bytes,QUrl final,QString err){
   auto list=err.isEmpty()&&final.host()=="api.cnyes.com"?parseCnyes(bytes):QVariantList{};
   finishList("鉅亨",list,err);
  });
  fetch(QUrl("https://news.ustv.com.tw/"),false,[this](QByteArray bytes,QUrl final,QString err){
   auto list=err.isEmpty()&&final.host()=="news.ustv.com.tw"?parseUstv(bytes):QVariantList{};
   finishList("非凡",list,err);
  });
 }
 Q_INVOKABLE void open(QVariantMap row){
  stopArticle();selected=row;opened=true;body.clear();bodyMsg="正在下載新聞內文…";loading=true;emit changed();
  const QUrl u(row.value("url").toString());
  if(!articleUrl(u)){loading=false;bodyMsg="無有效原文連結";emit changed();return;}
  auto cached=bodyCache.value(u.toString());
  if(!cached.isEmpty()){body=cached;loading=false;bodyMsg="本次已讀快取｜原文擷取";emit changed();return;}
  quint64 token=generation;
  articleReply=fetch(u,false,[this,token,u](QByteArray bytes,QUrl final,QString err){
   if(token!=generation)return;
   articleReply=nullptr;loading=false;
   if(!err.isEmpty()||!articleUrl(final)||final.host()!=u.host()){bodyMsg="無法取得內文，請開啟原網頁";emit changed();return;}
   bool summary=false;body=extract(bytes,&summary);
   if(body.isEmpty()){QString s=selected.value("summary").toString();if(!s.isEmpty()){body<<s;summary=true;}}
   if(body.isEmpty())bodyMsg="未辨識到內文，請開啟原網頁";
   else if(summary)bodyMsg="僅取得摘要，完整內容請開啟原網頁";
   else {bodyMsg="原文擷取｜"+QString::number(body.size())+" 段（可能非全文）";if(bodyCache.size()>=80)bodyCache.clear();bodyCache[u.toString()]=body;}
   emit changed();
  });
 }
 Q_INVOKABLE void closeArticle(){stopArticle();opened=false;body.clear();selected.clear();bodyMsg.clear();emit changed();}
 Q_INVOKABLE void retry(){if(opened){auto row=selected;bodyCache.remove(url());open(row);}}
 Q_INVOKABLE void openExternal(){if(articleUrl(QUrl(url())))emit externalRequested(url());}
 Q_INVOKABLE void speak(){
#ifdef Q_OS_ANDROID
  if(body.isEmpty())return;
  auto ctx=QNativeInterface::QAndroidApplication::context();auto t=QJniObject::fromString(title()+"。\n"+body.join("\n"));
  QJniObject::callStaticMethod<void>("org/fred/morningbrief/TaiwanSpeech","speak","(Landroid/content/Context;Ljava/lang/String;)V",ctx.object<jobject>(),t.object<jstring>());
#endif
 }
 Q_INVOKABLE void stopSpeech(){
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>("org/fred/morningbrief/TaiwanSpeech","stop","()V");
#endif
 }
 static bool selfTest(){
  auto a=parseCnyes(R"JSON({"items":{"data":[{"newsId":123456,"title":"台股測試新聞","publishAt":1797139200,"categoryName":"台股","summary":"測試摘要"},{"newsId":123456,"title":"重複"}]}})JSON");
  if(a.size()!=1||a.first().toMap().value("url").toString()!="https://news.cnyes.com/news/id/123456"||a.first().toMap().value("published").toLongLong()!=1797139200)return false;
  auto b=parseUstv(QByteArray(R"HTML(<a href="/newsdetail/202612131234">台股今日市場測試新聞</a><a href="/newsdetail/202612131234">台股重複標題測試</a><a href="https://other.example/newsdetail/123">外部測試不採用</a>)HTML"));
  if(b.size()!=1||b.first().toMap().value("published").toLongLong()!=0)return false;
  bool sum=false;
  auto p=extract(QByteArray(R"HTML(<script type="application/ld+json">{"@type":"NewsArticle","articleBody":"台灣市場今天出現新的產業變化，投資人持續觀察企業公布的最新營收表現。半導體與記憶體相關產業的市場需求與資本支出變動受到關注。公司也將公布新的營運展望與財務資訊，供市場了解未來營運情況。"}</script>)HTML"),&sum);
  if(p.isEmpty()||sum)return false;
  auto s=extract(QByteArray(R"HTML(<meta name="description" content="這是一段新聞摘要，不是完整正文。">)HTML"),&sum);
  if(s.isEmpty()||!sum)return false;
  qInfo()<<"TW_NEWS_TEST_OK";return true;
 }
signals:void changed();void externalRequested(QString);
private:
 using Callback=std::function<void(QByteArray,QUrl,QString)>;
 QNetworkAccessManager net;QVariantList rows;QMap<QString,QVariantList> sourceRows;QMap<QString,QStringList> bodyCache;
 QVariantMap selected;QStringList body,report;QString listMsg="按更新取得台股新聞",bodyMsg;
 int remaining=0;bool opened=false,loading=false;quint64 generation=0;QPointer<QNetworkReply> articleReply;
 void stopArticle(){++generation;if(articleReply){articleReply->abort();articleReply=nullptr;}loading=false;stopSpeech();}
 static QString plain(QString s){return QTextDocumentFragment::fromHtml(s).toPlainText().trimmed();}
 static QTimeZone twZone(){return QTimeZone("Asia/Taipei");}
 static qint64 dateValue(QJsonValue v){
  bool ok=false;auto t=v.isDouble()?qint64(v.toDouble()):v.toString().toLongLong(&ok);
  if(v.isDouble()||ok){if(t>4102444800LL)t/=1000;return t>=946684800&&t<=QDateTime::currentSecsSinceEpoch()+86400?t:0;}
  const auto s=v.toString();auto dt=QDateTime::fromString(s,Qt::ISODate);
  if(!dt.isValid()||(!s.endsWith("Z")&&!QRegularExpression(R"([+-]\d\d:?\d\d$)").match(s).hasMatch()))return 0;
  return dt.toSecsSinceEpoch();
 }
 static QVariantMap makeRow(QString title,QString url,QString source,QString category,qint64 time,QString summary={}){
  return {{"title",title},{"url",url},{"source",source},{"category",category},{"published",time},{"timeText",time?QDateTime::fromSecsSinceEpoch(time,twZone()).toString("MM/dd HH:mm"):"時間未確認"},{"summary",summary}};
 }
 static bool articleUrl(const QUrl&u){
  if(u.scheme()!="https"||!u.userInfo().isEmpty()||u.port(-1)!=-1)return false;
  if(u.host()=="news.cnyes.com")return QRegularExpression("^/news/id/[0-9]+/?$").match(u.path()).hasMatch();
  if(u.host()=="news.ustv.com.tw")return QRegularExpression("^/newsdetail/[A-Za-z0-9_-]+/?$").match(u.path()).hasMatch();
  return false;
 }
 static QVariantList parseCnyes(QByteArray data){
  auto doc=QJsonDocument::fromJson(data);auto arr=doc.object().value("items").toObject().value("data").toArray();QVariantList out;QSet<QString> seen;
  for(auto v:arr){auto o=v.toObject();QString id=o.value("newsId").toVariant().toString(),title=plain(o.value("title").toString());if(!QRegularExpression("^[0-9]+$").match(id).hasMatch()||title.size()<4||seen.contains(id))continue;
   seen.insert(id);out<<makeRow(title,"https://news.cnyes.com/news/id/"+id,"鉅亨",plain(o.value("categoryName").toString()),dateValue(o.value("publishAt")),plain(o.value("summary").toString()));if(out.size()>=30)break;
  }return out;
 }
 static QVariantList parseUstv(QByteArray data){
  QString html=QString::fromUtf8(data);QVariantList out;QSet<QString> seen;
  auto it=QRegularExpression(R"RX(<a\b[^>]*\bhref\s*=\s*["']([^"']+)["'][^>]*>(.*?)</a\s*>)RX",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(html);
  while(it.hasNext()&&out.size()<30){auto m=it.next();QUrl u=QUrl("https://news.ustv.com.tw/").resolved(QUrl(m.captured(1)));u.setQuery(QString());u.setFragment(QString());QString k=u.toString();if(u.host()!="news.ustv.com.tw"||!articleUrl(u)||seen.contains(k))continue;
   QString title=plain(m.captured(2));if(title.size()<8)continue;
   // Never infer today from an HH:mm or assign a nearby article's timestamp.
   auto tm=QRegularExpression(R"RX(<time\b[^>]*\bdatetime\s*=\s*["']([^"']+)["'])RX",QRegularExpression::CaseInsensitiveOption).match(m.captured(2));
   seen.insert(k);out<<makeRow(title,k,"非凡","",tm.hasMatch()?dateValue(QJsonValue(tm.captured(1))):0);
  }return out;
 }
 static void jsonBodies(QJsonValue v,QStringList&out,int depth=0){
  if(depth>35||out.size()>30)return;
  if(v.isArray()){for(auto x:v.toArray())jsonBodies(x,out,depth+1);return;}if(!v.isObject())return;
  auto o=v.toObject();auto b=o.value("articleBody").toString();if(b.size()>50)out<<b;
  for(auto it=o.begin();it!=o.end();++it)if(it.value().isObject()||it.value().isArray())jsonBodies(it.value(),out,depth+1);
 }
 static QStringList cleanBody(QString s){
  s.remove(QRegularExpression(R"(<(?:script|style|aside|nav|footer)\b[^>]*>[\s\S]*?</(?:script|style|aside|nav|footer)\s*>)",QRegularExpression::CaseInsensitiveOption));
  s.replace(QRegularExpression(R"(<br\s*/?>|</(?:p|div|li|h[1-6])\s*>)",QRegularExpression::CaseInsensitiveOption),"\n");
  QStringList result;
  for(auto line:s.split(QRegularExpression("[\\r\\n]+"),Qt::SkipEmptyParts)){line=plain(line).simplified();if(line.size()<8||result.contains(line))continue;
   if(line.startsWith("延伸閱讀")||line.startsWith("更多鉅亨報導")||line.startsWith("相關新聞")||line.startsWith("文章標籤")||line.startsWith("下載APP")||line.startsWith("本文授權")||line.startsWith("圖：")||line.startsWith("▲"))continue;
   result<<line;if(result.join("").size()>=18000)break;
  }return result;
 }
 static QStringList extract(QByteArray data,bool *summary){
  *summary=false;QString html=QString::fromUtf8(data);QStringList candidates,best;
  auto si=QRegularExpression(R"RX(<script\b[^>]*(?:application/ld\+json|__NEXT_DATA__)[^>]*>(.*?)</script\s*>)RX",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(html);
  while(si.hasNext()){auto d=QJsonDocument::fromJson(si.next().captured(1).trimmed().toUtf8());if(d.isObject())jsonBodies(d.object(),candidates);else if(d.isArray())jsonBodies(d.array(),candidates);}
  for(auto c:candidates){auto b=cleanBody(c);if(b.join("").size()>best.join("").size())best=b;}
  if(best.join("").size()>=80)return best;
  // Only article or explicit content containers. Never treat the entire homepage/main as a body.
  auto bi=QRegularExpression(R"RX(<article\b[^>]*>(.*?)</article\s*>|<div\b[^>]*(?:class|id)\s*=\s*["'][^"']*(?:article-content|news-content|post-content|article-body|articleBody)[^"']*["'][^>]*>(.*?)</div\s*>)RX",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(html);
  while(bi.hasNext()){auto m=bi.next();QString raw=m.captured(1).isEmpty()?m.captured(2):m.captured(1);QStringList ps;
   auto pi=QRegularExpression(R"(<p\b[^>]*>(.*?)</p\s*>)",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).globalMatch(raw);while(pi.hasNext())ps<<pi.next().captured(1);
   auto b=cleanBody(ps.isEmpty()?raw:ps.join("\n"));if(b.join("").size()>best.join("").size())best=b;
  }if(best.join("").size()>=80)return best;
  auto mi=QRegularExpression(R"RX(<meta\b[^>]*>)RX",QRegularExpression::CaseInsensitiveOption).globalMatch(html);
  while(mi.hasNext()){auto tag=mi.next().captured();if(!QRegularExpression(R"RX((?:name|property)\s*=\s*["'](?:description|og:description)["'])RX",QRegularExpression::CaseInsensitiveOption).match(tag).hasMatch())continue;auto m=QRegularExpression(R"RX(\bcontent\s*=\s*(?:"([^"]*)"|'([^']*)'))RX",QRegularExpression::CaseInsensitiveOption).match(tag);QString d=plain(m.captured(1).isEmpty()?m.captured(2):m.captured(1));if(d.size()>=10){*summary=true;return {d};}}
  return {};
 }
 QNetworkReply* fetch(QUrl u,bool json,Callback cb){
  QNetworkRequest req(u);req.setTransferTimeout(12000);req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
  req.setRawHeader("User-Agent","Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/122.0.0.0 Safari/537.36");
  req.setRawHeader("Accept-Language","zh-TW,zh;q=0.9,en;q=0.7");req.setRawHeader("Accept",json?"application/json":"text/html,application/xhtml+xml,*/*;q=0.5");
  if(u.host()=="news.ustv.com.tw")req.setRawHeader("Referer","https://news.ustv.com.tw/");
  auto*r=net.get(req);auto*timer=new QTimer(r);timer->setSingleShot(true);connect(timer,&QTimer::timeout,r,&QNetworkReply::abort);timer->start(15000);
  connect(r,&QNetworkReply::readyRead,r,[r]{if(r->bytesAvailable()>8000000)r->abort();});
  connect(r,&QNetworkReply::finished,this,[r,cb]{auto bytes=r->readAll();auto final=r->url();QString err=r->error()==QNetworkReply::NoError&&bytes.size()<=8000000?QString():QString("HTTP %1 / %2").arg(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()).arg(r->errorString());r->deleteLater();cb(bytes,final,err);});
  return r;
 }
 void finishList(QString src,QVariantList list,QString err){
  if(!list.isEmpty()){sourceRows[src]=list;report<<src+" "+QString::number(list.size())+"則";}
  else{report<<src+(sourceRows.value(src).isEmpty()?" 無資料":" 更新失敗（保留舊列表）");if(!err.isEmpty())qWarning().noquote()<<"TW_NEWS_SOURCE"<<src<<err;}
  --remaining;rows.clear();for(auto key:QStringList{"鉅亨","非凡"})for(auto item:sourceRows.value(key))rows<<item;
  std::stable_sort(rows.begin(),rows.end(),[](const QVariant&a,const QVariant&b){return a.toMap().value("published").toLongLong()>b.toMap().value("published").toLongLong();});
  listMsg=(remaining?"更新中｜":"")+report.join("｜");emit changed();
 }
};
