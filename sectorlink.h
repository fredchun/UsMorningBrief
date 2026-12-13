#pragma once
#include "market.h"
#include <QtSql>
#include <QtCore>
#include <cmath>
#include <algorithm>

// PC-only consumer of the existing Market interface. No network changes, no shared DB writes.
class SectorLink final : public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantList sectors READ sectors NOTIFY changed)
 Q_PROPERTY(QStringList dates READ dates NOTIFY changed)
 Q_PROPERTY(QString selectedDate READ selectedDate NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString databasePath READ databasePath CONSTANT)
 Q_PROPERTY(bool ready READ ready CONSTANT)
 Q_PROPERTY(QStringList availableSymbols READ availableSymbols CONSTANT)
public:
 explicit SectorLink(Market *m, const QString &path={},QObject *parent=nullptr):QObject(parent),market(m){
  for(const auto &v:m->pages()){auto p=v.toList();if(p.value(2).toString()!="close")continue;for(const auto &r:p.value(3).toList()){auto a=r.toList();names[a.value(1).toString()]=a.value(0).toString();}}
  dbPath=path.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/sector_link_pc.sqlite":path;
  conn=QString("sector-pc-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
  QDir().mkpath(QFileInfo(dbPath).absolutePath());db=QSqlDatabase::addDatabase("QSQLITE",conn);db.setDatabaseName(dbPath);
  if(!db.open()){fail(db.lastError().text());return;}
  QSqlQuery q(db);q.exec("PRAGMA busy_timeout=5000");q.exec("PRAGMA foreign_keys=ON");
  if(!q.exec("CREATE TABLE IF NOT EXISTS pc_groups(id TEXT PRIMARY KEY,name TEXT NOT NULL,us TEXT NOT NULL,tw TEXT NOT NULL)")||
     !q.exec("CREATE TABLE IF NOT EXISTS pc_meta(key TEXT PRIMARY KEY,value TEXT NOT NULL)")||
     !q.exec("CREATE TABLE IF NOT EXISTS pc_round(id INTEGER PRIMARY KEY AUTOINCREMENT,captured_utc TEXT NOT NULL,us_date TEXT NOT NULL,us_trading INTEGER NOT NULL,quote_count INTEGER NOT NULL)")||
     !q.exec("CREATE INDEX IF NOT EXISTS pc_round_date ON pc_round(us_date,us_trading,id)")||
     !q.exec("CREATE TABLE IF NOT EXISTS pc_quote(round_id INTEGER NOT NULL REFERENCES pc_round(id) ON DELETE CASCADE,symbol TEXT NOT NULL,quote_date TEXT,source TEXT,eligible INTEGER NOT NULL,reference INTEGER NOT NULL,raw_json TEXT NOT NULL,PRIMARY KEY(round_id,symbol))")){
      fail(q.lastError().text());return;}
  if(!q.exec("SELECT value FROM pc_meta WHERE key='seeded'")){fail(q.lastError().text());return;}
  if(!q.next()){
   q.finish();if(!db.transaction()){fail(db.lastError().text());return;}
   const QList<QStringList> seed={
    {"foundry","晶圓製造","TSM,UMC","2330 台積電,2303 聯電,5347 世界,6770 力積電"},
    {"equipment","半導體設備與耗材","ASML,AMAT,LRCX,KLAC","3680 家登,1560 中砂,6196 帆宣,3583 辛耘,3131 弘塑"},
    {"chips","AI 晶片與 ASIC","NVDA,AMD,AVGO,MRVL","3661 世芯-KY,3443 創意,3035 智原,3529 力旺"},
    {"servers","AI 伺服器品牌","DELL,SMCI","2382 廣達,3231 緯創,3706 神達,6669 緯穎,2317 鴻海,2376 技嘉"},
    {"cloud","雲端與資料中心","MSFT,AMZN,GOOGL,META","2382 廣達,6669 緯穎,3231 緯創,2308 台達電"},
    {"optics","光通訊","COHR,LITE","6442 光聖,3081 聯亞,3163 波若威,4908 前鼎,4979 華星光"},
    {"network","網通與高速傳輸","ANET,CSCO,MRVL","2345 智邦,6285 啟碁,5388 中磊,3596 智易"},
    {"memory","記憶體與儲存","MU,SNDK,WDC,STX","2408 南亞科,2344 華邦電,2337 旺宏,8299 群聯,3260 威剛"},
    {"power","電源與散熱","VRT,ETN","2308 台達電,2301 光寶科,3017 奇鋐,3324 雙鴻,3653 健策"},
    {"consumer","消費電子","AAPL,QCOM,HPQ,DELL","3008 大立光,3406 玉晶光,2317 鴻海,4938 和碩"},
    {"packaging","封測與測試","ASX,IMOS","3711 日月光投控,8150 南茂,2449 京元電子"}
   };
   bool ok=true;for(const auto &a:seed){q.prepare("INSERT INTO pc_groups VALUES(?,?,?,?)");for(auto v:a)q.addBindValue(v);if(!q.exec()){ok=false;break;}}
   if(ok)ok=q.exec("INSERT INTO pc_meta VALUES('seeded','1')");
   if(!ok||!db.commit()){db.rollback();fail(q.lastError().text());return;}
  }
  usable=true;loadDates();reload();
  connect(market,&Market::changed,this,[this]{
   if(market->busy()){wasBusy=true;return;}
   if(!wasBusy||!market->loaded())return;wasBusy=false;
   if(!archive(market->roundQuotes(),market->usQuoteTarget(),market->core().value("trading").toBool()))return;
   bool follow=selected.isEmpty()||(!dayList.isEmpty()&&selected==dayList.first());
   loadDates();if(follow&&!dayList.isEmpty())selected=dayList.first();reload();
  });
 }
 ~SectorLink() override {db.close();db=QSqlDatabase();QSqlDatabase::removeDatabase(conn);}
 QVariantList sectors()const{return rows;}
 QStringList dates()const{return dayList;}
 QString selectedDate()const{return selected;}
 QString status()const{return msg;}
 QString databasePath()const{return dbPath;}
 bool ready()const{return usable;}
 QStringList availableSymbols()const{return names.keys();}
 Q_INVOKABLE void selectDate(const QString &d){if(!dayList.contains(d))return;selected=d;reload();}
 Q_INVOKABLE bool saveGroup(QString id,QString title,QString us,QString tw){
  if(!usable)return false;title=title.trimmed();auto syms=split(us),tws=split(tw);
  if(title.isEmpty()||title.size()>80||syms.isEmpty()||syms.size()>30||tws.size()>80){fail(QStringLiteral("板塊名稱或成員數量不正確"));return false;}
  for(auto &x:syms){x=x.toUpper();if(!names.contains(x)){fail(QStringLiteral("現有行情清單沒有：")+x);return false;}}
  syms.removeDuplicates();if(id.isEmpty())id=QUuid::createUuid().toString(QUuid::WithoutBraces);
  QSqlQuery q(db);q.prepare("INSERT INTO pc_groups(id,name,us,tw) VALUES(?,?,?,?) ON CONFLICT(id) DO UPDATE SET name=excluded.name,us=excluded.us,tw=excluded.tw");
  q.addBindValue(id);q.addBindValue(title);q.addBindValue(syms.join(','));q.addBindValue(tws.join(','));
  if(!q.exec()){fail(q.lastError().text());return false;}reload();return true;
 }
 Q_INVOKABLE bool removeGroup(QString id){if(!usable||id.isEmpty())return false;QSqlQuery q(db);q.prepare("DELETE FROM pc_groups WHERE id=?");q.addBindValue(id);if(!q.exec()){fail(q.lastError().text());return false;}reload();return true;}
 Q_INVOKABLE QVariantList history(QString id)const{
  QVariantList out;if(!usable)return out;
  QSqlQuery g(db);g.prepare("SELECT us FROM pc_groups WHERE id=?");g.addBindValue(id);if(!g.exec()||!g.next())return out;
  auto syms=split(g.value(0).toString());
  QStringList ds;for(auto d:dayList)if(selected.isEmpty()||d<=selected){ds<<d;if(ds.size()==30)break;}
  std::reverse(ds.begin(),ds.end());for(auto d:ds){auto s=summarize(syms,readRound(d));out.append(QVariantMap{{"date",d},{"valid",s.value("valid")},{"score",s.value("score")},{"count",s.value("count")},{"reference",s.value("reference")}});}return out;
 }
 static bool selfTest(Market *market){
  QTemporaryDir temp;if(!temp.isValid())return false;
  const QString path=temp.filePath("test.sqlite");
  {
   SectorLink s(market,path);if(!s.ready())return false;
   auto q=[](double pct,bool ref){return QVariantMap{{"date","2026-12-11"},{"price",100.0+pct},{"previous",100.0},{"pct",pct},{"source","TEST FIXTURE"},{"daily_close",true},{"close_unconfirmed",ref}};};
   QVariantMap x{{"ASML",q(5.30,false)},{"AMAT",q(4.37,false)},{"KLAC",q(4.29,true)},{"LRCX",q(2.0,false)},{"DELL",q(-8.85,false)},{"SMCI",q(-3.53,false)},{"^SOX",q(4.24,false)},{"TWD=X",QVariantMap{{"error","missing"}}}};
   if(!s.archive(x,"2026-12-11",false,true))return false;
   s.loadDates();s.reload();if(s.dates().size()!=1)return false;
   bool a=false,b=false;for(auto v:s.sectors()){auto r=v.toMap();if(r.value("id")=="equipment")a=r.value("valid").toBool()&&std::abs(r.value("score").toDouble()-3.99)<1e-8&&r.value("reference").toInt()==1;if(r.value("id")=="servers")b=r.value("valid").toBool()&&std::abs(r.value("score").toDouble()+6.19)<1e-8;}
   if(!a||!b||s.history("equipment").size()!=1)return false;
   if(s.saveGroup("bad","Invalid","NOT_IN_CATALOG",""))return false;
   if(!s.saveGroup("test","測試","ASML,ASML,AMAT","2330 台積電"))return false;
   if(!s.archive(x,"2026-12-14",true,true))return false; // intraday never replaces close history
  }
  {SectorLink s(market,path);if(!s.ready()||s.dates().size()!=1||s.history("test").size()!=1)return false;}
  qInfo()<<"SECTOR_PC_TEST_OK";return true;
 }
signals:void changed();
private:
 Market *market;QSqlDatabase db;QString conn,dbPath,msg,selected;QMap<QString,QString> names;QStringList dayList;QVariantList rows;bool usable=false,wasBusy=false;
 void fail(QString text){msg=QStringLiteral("產業資料庫：")+text;emit changed();}
 static QStringList split(QString s){auto a=s.split(QRegularExpression("[,，;；\\n\\r]+"),Qt::SkipEmptyParts);for(auto &v:a)v=v.trimmed();a.removeAll("");a.removeDuplicates();return a;}
 static bool numeric(QVariant v){if(!v.isValid()||v.isNull()||v.metaType().id()==QMetaType::Bool)return false;bool ok=false;double n=v.toDouble(&ok);return ok&&std::isfinite(n);}
 static bool validQuote(const QVariantMap &q,QString date){return !q.contains("error")&&q.value("date").toString()==date&&!q.value("source").toString().isEmpty()&&numeric(q.value("pct"))&&numeric(q.value("price"))&&numeric(q.value("previous"))&&q.value("price").toDouble()>0&&q.value("previous").toDouble()>0;}
 bool archive(const QVariantMap &quotes,QString target,bool trading,bool fixture=false){
  if(!usable||quotes.isEmpty()||!QDate::fromString(target,Qt::ISODate).isValid())return false;
  if(!db.transaction()){fail(db.lastError().text());return false;}QSqlQuery q(db);
  q.prepare("INSERT INTO pc_round(captured_utc,us_date,us_trading,quote_count) VALUES(?,?,?,?)");q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));q.addBindValue(target);q.addBindValue(trading?1:0);q.addBindValue(quotes.size());
  bool ok=q.exec();auto rid=q.lastInsertId();
  if(ok)for(auto it=quotes.constBegin();it!=quotes.constEnd();++it){auto v=it.value().toMap();bool eligible=names.contains(it.key())&&!trading&&validQuote(v,target)&&(fixture||market->usQuoteReady(v));
   bool reference=!v.value("daily_close").toBool()||v.value("close_unconfirmed").toBool()||v.value("reference").toBool();
   q.prepare("INSERT INTO pc_quote VALUES(?,?,?,?,?,?,?)");q.addBindValue(rid);q.addBindValue(it.key());q.addBindValue(v.value("date").toString());q.addBindValue(v.value("source").toString());q.addBindValue(eligible?1:0);q.addBindValue(reference?1:0);q.addBindValue(QString::fromUtf8(QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact)));
   if(!q.exec()){ok=false;break;}
  }
  if(!ok||!db.commit()){auto e=q.lastError().text();db.rollback();fail(e.isEmpty()?db.lastError().text():e);return false;}return true;
 }
 void loadDates(){dayList.clear();QSqlQuery q(db);if(q.exec("SELECT DISTINCT r.us_date FROM pc_round r WHERE r.us_trading=0 AND EXISTS(SELECT 1 FROM pc_quote x WHERE x.round_id=r.id AND x.eligible=1) ORDER BY r.us_date DESC"))while(q.next())dayList<<q.value(0).toString();if(!dayList.contains(selected))selected=dayList.value(0);}
 QVariantMap readRound(QString date)const{
  QVariantMap out;QSqlQuery q(db);q.prepare("SELECT x.symbol,x.eligible,x.reference,x.raw_json FROM pc_quote x WHERE x.round_id=(SELECT MAX(r.id) FROM pc_round r WHERE r.us_date=? AND r.us_trading=0 AND EXISTS(SELECT 1 FROM pc_quote a WHERE a.round_id=r.id AND a.eligible=1))");
  q.addBindValue(date);if(q.exec())while(q.next()){auto v=QJsonDocument::fromJson(q.value(3).toString().toUtf8()).toVariant().toMap();v["eligible"]=q.value(1).toBool();v["pc_reference"]=q.value(2).toBool();out[q.value(0).toString()]=v;}return out;
 }
 QVariantMap summarize(QStringList syms,const QVariantMap &quotes)const{
  int n=0,refs=0;double sum=0;QVariantList members;
  for(auto sym:syms){auto q=quotes.value(sym).toMap();bool ok=q.value("eligible").toBool()&&numeric(q.value("pct"));bool ref=ok&&q.value("pc_reference").toBool();if(ok){++n;sum+=q.value("pct").toDouble();if(ref)++refs;}
   members.append(QVariantMap{{"symbol",sym},{"name",names.value(sym,sym)},{"valid",ok},{"reference",ref},{"pct",ok?q.value("pct"):QVariant()},{"price",ok?q.value("price"):QVariant()},{"date",q.value("date")},{"source",q.value("source")}});}
  bool valid=!syms.isEmpty()&&n>=qMin(2,int(syms.size()))&&double(n)/syms.size()>=.7;
  return {{"count",n},{"total",syms.size()},{"reference",refs},{"valid",valid},{"score",valid?QVariant(sum/n):QVariant()},{"members",members}};
 }
 void reload(){
  if(!usable)return;rows.clear();const auto quotes=readRound(selected);QSqlQuery q(db);
  if(!q.exec("SELECT id,name,us,tw FROM pc_groups ORDER BY name")){fail(q.lastError().text());return;}
  while(q.next()){auto r=summarize(split(q.value(2).toString()),quotes);r["id"]=q.value(0);r["name"]=q.value(1);r["us"]=q.value(2);r["tw"]=q.value(3);rows.append(r);}
  std::stable_sort(rows.begin(),rows.end(),[](const QVariant &a,const QVariant &b){auto x=a.toMap(),y=b.toMap();bool vx=x.value("valid").toBool(),vy=y.value("valid").toBool();if(vx!=vy)return vx;if(!vx)return x.value("name").toString()<y.value("name").toString();return x.value("score").toDouble()>y.value("score").toDouble();});
  msg=selected.isEmpty()?QStringLiteral("尚無已保存收盤資料；請更新全球行情。"):QStringLiteral("美股交易日 ")+selected+QStringLiteral("｜當前關聯字典回算｜依同輪有效樣本等權排序");
  if(!selected.isEmpty()&&selected!=market->usQuoteTarget())msg+=QStringLiteral("｜歷史／非最新目標日");emit changed();
 }
};
