#include "market.h"
#include <QTextCodec>
#include <QGuiApplication>
#include <QClipboard>
#include <QXmlStreamReader>
#include <QTextDocumentFragment>
#include <cmath>
#include <limits>
#include <algorithm>
#include <stdexcept>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif
static const double NaN=std::numeric_limits<double>::quiet_NaN();
static bool positive(double v){return std::isfinite(v)&&v>0;}
static QString iso(QDate d){return d.toString(Qt::ISODate);}
static QString enc(QString s){return QString::fromLatin1(QUrl::toPercentEncoding(s));}
static QStringList keys(QVariantMap m){return m.keys();}
QTimeZone Market::tw(){return QTimeZone(8*3600);}
QTimeZone Market::ny(){return QTimeZone("America/New_York");}
// NYSE regular holiday calendar 2026-2028 (official published schedule).
// https://www.nyse.com/trade/hours-calendars
static bool usClosed(QDate d){
    static const QStringList holidays{
        "2026-01-01","2026-01-19","2026-02-16","2026-04-03","2026-05-25","2026-06-19","2026-07-03","2026-09-07","2026-11-26","2026-12-25",
        "2027-01-01","2027-01-18","2027-02-15","2027-03-26","2027-05-31","2027-06-18","2027-07-05","2027-09-06","2027-11-25","2027-12-24",
        "2028-01-17","2028-02-21","2028-04-14","2028-05-29","2028-06-19","2028-07-04","2028-09-04","2028-11-23","2028-12-25"};
    return d.dayOfWeek()>5||holidays.contains(iso(d));
}
static QTime usEnd(QDate d){
    static const QStringList early{"2026-11-27","2026-12-24","2027-11-26","2028-07-03","2028-11-24"};
    return early.contains(iso(d))?QTime(13,0):QTime(16,0);
}
static QDate expectedUS(QDateTime local){
    if(!local.isValid())return {};
    auto d=local.date();
    if(local.time()<usEnd(d))d=d.addDays(-1);
    while(usClosed(d))d=d.addDays(-1);
    return d.year()>=2026&&d.year()<=2028?d:QDate{};
}
static bool usTrading(QDateTime local){
    return local.isValid()&&!usClosed(local.date())&&local.time()>=QTime(9,30)&&local.time()<usEnd(local.date());
}
QString Market::usQuoteTarget() const{
    auto local=now().toTimeZone(ny());
    return iso(usTrading(local)?local.date():expectedUS(local));
}
bool Market::usQuoteReady(QVariantMap q) const{
    auto local=now().toTimeZone(ny());
    auto d=day(usQuoteTarget());
    if(!d.isValid()||q.contains("error")||q.value("date").toString()!=iso(d))return false;
    if(q.value("daily_close").toBool())return !usTrading(local);
    if(!q.value("snapshot").toBool())return false;
    auto ts=QDateTime::fromSecsSinceEpoch(q.value("market_ts").toLongLong(),ny());
    auto cutoff=QDateTime(d,usEnd(d),ny());
    auto reference=usTrading(local)?local:cutoff;
    return ts.date()==d&&ts.time()>=QTime(9,30)&&ts<=cutoff&&ts<=now().addSecs(90)&&ts.secsTo(reference)<=20*60;
}
static bool mainUSIndex(QString s){return QStringList{"^SOX","^IXIC","^GSPC","^DJI"}.contains(s);}
static const QMap<QString,QString> investingIndexPaths{{"^SOX","phlx-semiconductor"},{"^IXIC","nasdaq-composite"},{"^GSPC","us-spx-500"},{"^DJI","us-30"}};
Market::Market(QObject *p):QObject(p){QFile f(":/catalog.json"); if(f.open(QIODevice::ReadOnly))cfg=json(f.readAll()).toMap(); for(auto page:pages()){auto a=page.toList();for(auto item:a.value(3).toList())kinds[item.toList().value(1).toString()]=a.value(2);}}
QVariant Market::json(QByteArray b){auto d=QJsonDocument::fromJson(b);return d.toVariant();}
QString Market::clean(QString t){return t.normalized(QString::NormalizationForm_KC).remove(QRegularExpression("\\s+")).replace(QChar(0x2212),'-');}
double Market::num(QVariant v){if(!v.isValid()||v.isNull()||v.metaType().id()==QMetaType::Bool)return NaN;bool ok=false; double x=clean(v.toString()).remove(',').remove('%').toDouble(&ok);return ok&&std::isfinite(x)?x:NaN;}
QString Market::decode(QByteArray b){QStringDecoder d(QStringDecoder::Utf8);QString t=d(b);if(!d.hasError())return t.remove(QChar(0xfeff));auto c=QTextCodec::codecForName("Big5-HKSCS");if(!c)c=QTextCodec::codecForName("Big5");return c?c->toUnicode(b):t;}
QDate Market::day(QString s){s=s.trimmed();for(auto fmt:{"yyyy-MM-dd","yyyy/MM/dd","yyyy/M/d","M/d/yyyy","MM/dd/yyyy","yyyyMMdd"}){auto d=QDate::fromString(s,QString::fromLatin1(fmt));if(d.isValid())return d;}for(auto fmt:{"MMM d, yyyy","MMM dd, yyyy","MMMM d, yyyy"}){auto d=QLocale(QLocale::English,QLocale::UnitedStates).toDate(s,QString::fromLatin1(fmt));if(d.isValid())return d;}auto m=QRegularExpression("^(\\d{2,3})[/-](\\d{1,2})[/-](\\d{1,2})$").match(s);return m.hasMatch()?QDate(m.captured(1).toInt()+1911,m.captured(2).toInt(),m.captured(3).toInt()):QDate();}
Market::Rows Market::csv(QString t){Rows out;QStringList row;QString cell;bool quoted=false;for(qsizetype i=0;i<t.size();++i){auto c=t[i];if(c=='"'){if(quoted&&i+1<t.size()&&t[i+1]=='"'){cell+='"';++i;}else quoted=!quoted;}else if(!quoted&&(c==','||c=='\n')){row<<cell.trimmed();cell.clear();if(c=='\n'){out<<row;row.clear();}}else if(c!='\r')cell+=c;}if(!cell.isEmpty()||!row.isEmpty()){row<<cell.trimmed();out<<row;}return out;}
Market::Pairs Market::csvPairs(QString t,QString column){auto rows=csv(t);Pairs out;if(rows.isEmpty())return out;auto h=rows.takeFirst();for(auto &s:h)s=s.trimmed().toLower();int date=h.indexOf("date");if(date<0)date=h.indexOf("observation_date");int val=h.indexOf(column.toLower());if(date<0||val<0)return out;for(auto r:rows)if(r.size()>qMax(date,val))out.append({r[date],r[val]});return out;}
Market::Rows Market::htmlRows(QString t){Rows out;auto flags=QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption;auto it=QRegularExpression("<tr\\b[^>]*>(.*?)</tr\\s*>",flags).globalMatch(t);while(it.hasNext()){QStringList row;auto ci=QRegularExpression("<t[dh]\\b[^>]*>(.*?)</t[dh]\\s*>",flags).globalMatch(it.next().captured(1));while(ci.hasNext())row<<QTextDocumentFragment::fromHtml(ci.next().captured(1)).toPlainText().trimmed();if(!row.isEmpty())out<<row;}return out;}
QVariantMap Market::daily(QString s,Pairs pairs,QString source,bool ref)const{auto local=now().toTimeZone(s=="TWD=X"||s=="^TWII"||s=="^STI"||ref?tw():ny());QMap<QDate,double> v;for(auto p:pairs){auto d=day(p.first);auto x=num(p.second);if(!d.isValid()||d.dayOfWeek()>5||d>local.date()||!positive(x))continue;if(kinds.value(s)=="close"&&(usClosed(d)||(d==local.date()&&local.time()<usEnd(d))))continue;if(kinds.value(s)!="close"&&!ref&&d==local.date()&&local.time().hour()<(s=="TWD=X"?17:s=="^TWII"?14:s=="^STI"?17:16))continue;v[d]=x;}if(v.size()<2||v.lastKey().daysTo(local.date())>10)return {};auto it=v.constEnd();--it;auto d=it.key();double p=it.value();--it;double prev=it.value();return {{"symbol",s},{"price",p},{"previous",prev},{"change",p-prev},{"pct",(p/prev-1)*100},{"date",iso(d)},{"prev_date",iso(it.key())},{"source",source},{"daily_close",!ref},{"reference",ref}};}
QVariantMap Market::snapshot(QString s,double p,double prev,QDateTime ts,QString source)const{if(!positive(p)||!positive(prev)||!ts.isValid()||ts.secsTo(now())< -90||ts.secsTo(now())>864000)return {};bool close=kinds.value(s)=="close";auto local=ts.toTimeZone(close?ny():tw());if(close){auto d=local.date();auto closing=usEnd(d);int end=closing.hour()*60+closing.minute();int mins=local.time().hour()*60+local.time().minute();if(usClosed(d)||mins<end||mins>end+5)return {};}return {{"symbol",s},{"price",p},{"previous",prev},{"change",p-prev},{"pct",(p/prev-1)*100},{"date",iso(local.date())},{"prev_date","來源昨收"},{"source",source},{"snapshot",true},{"market_ts",ts.toSecsSinceEpoch()}};}
QVariantMap Market::anueRow(QString s,QString dt,QString p0,QString c0,QString pct0)const{auto today=now().toTimeZone(tw()).date();dt=clean(dt);auto m=QRegularExpression("^(\\d{1,2})/(\\d{1,2})$").match(dt);auto d=m.hasMatch()?QDate(today.year(),m.captured(1).toInt(),m.captured(2).toInt()):day(dt);if(m.hasMatch()&&d>today)d=d.addYears(-1);if(!d.isValid()||d.dayOfWeek()>5||d.daysTo(today)<0||d.daysTo(today)>4)return {};double p=num(p0),c=num(c0),pct=num(pct0),prev=p-c;if(!positive(p)||!positive(prev)||!std::isfinite(c)||!std::isfinite(pct)||std::abs(c/prev*100-pct)>0.08)return {};return {{"symbol",s},{"price",p},{"previous",prev},{"change",c},{"pct",c/prev*100},{"date",iso(d)},{"prev_date","來源昨收"},{"source","鉅亨日收盤"},{"daily_close",true}};}
QVariantMap Market::anueUS(QString s,QString html)const{const QMap<QString,QString> aliases{{"^DJI","INDU"},{"^GSPC","SPX"},{"^IXIC","NASDAQ"},{"^SOX","SOX"}};QString pageSymbol=aliases.value(s,s);auto h=QRegularExpression("<h1\\b[^>]*>(.*?)</h1\\s*>",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).match(html);if(!h.hasMatch()||!QRegularExpression("(?<![A-Z0-9])US-"+QRegularExpression::escape(pageSymbol)+"(?![A-Z0-9])",QRegularExpression::CaseInsensitiveOption).match(QTextDocumentFragment::fromHtml(h.captured(1)).toPlainText()).hasMatch())return {};bool activeTable=false;QVariantMap best;auto local=now().toTimeZone(ny());for(auto r:htmlRows(html)){for(auto &c:r)c=clean(c);if(r.mid(0,8)==QStringList{"日期","收盤價","漲跌","漲%","開盤價","最高價","最低價","昨收"}){activeTable=true;continue;}if(!activeTable)continue;if(r.size()!=8||!QRegularExpression("^\\d{4}/\\d{1,2}/\\d{1,2}$").match(r[0]).hasMatch()){activeTable=false;continue;}auto d=day(r[0]);if(d>local.date()||usClosed(d)||(d==local.date()&&local.time()<usEnd(d)))continue;double prev=num(r[7]);if(!positive(prev)||!std::isfinite(num(r[1]))||!std::isfinite(num(r[2]))||std::abs(num(r[1])-num(r[2])-prev)>0.025)continue;auto q=anueRow(s,r[0],r[1],r[2],r[3]);if(!q.isEmpty()&&q.value("date").toString()>best.value("date").toString()){q["source"]=aliases.contains(s)?"鉅亨指數收盤":"鉅亨美股收盤";best=q;}}return best;}
QVariantMap Market::commodity(QString s,QString html)const{auto spec=cfg.value("COMMODITY_FEEDS").toMap().value(s).toList();QVariantMap best;for(auto r:htmlRows(html)){if(r.size()<7||clean(r[1])!=spec.value(1).toString()||clean(r[2])!=spec.value(2).toString()||clean(r[3])!=spec.value(3).toString())continue;auto q=anueRow(s,r[0],r[4],r[5],r[6]);if(!q.isEmpty()&&q.value("date").toString()>best.value("date").toString())best=q;}return best;}
QVariantMap Market::anueTable(QString mode,QString html,QStringList wanted)const{auto names=cfg.value(mode=="futures"?"ANUE_INDEX_FUTURES":"ANUE_ASIA").toMap();QVariantMap out;for(auto r:htmlRows(html)){QString s;int ix=0;if(mode=="sti"){if(r.size()!=8||!QRegularExpression("^\\d{4}/\\d{1,2}/\\d{1,2}$").match(clean(r[0])).hasMatch())continue;if(!positive(num(r[7]))||std::abs(num(r[1])-num(r[2])-num(r[7]))>0.05)continue;s="^STI";ix=1;}else{if(r.size()<6)continue;s=names.value(clean(r[1])).toString();ix=mode=="futures"?3:2;}if(!wanted.contains(s))continue;auto q=anueRow(s,r[0],r[ix],r[ix+1],r[ix+2]);if(!q.isEmpty()&&q.value("date").toString()>out.value(s).toMap().value("date").toString())out[s]=q;}return out;}
void Market::note(QString s,QString e){QString t=s+"："+e.left(100);if(!notes.contains(t))notes<<t;}
QStringList Market::missing()const{QStringList out;for(auto s:kinds.keys())if(!current.contains(s))out<<s;return out;}
void Market::merge(QString s,QVariantMap q){if(q.isEmpty()||!kinds.contains(s))return;
    // Reject stale US cash quotes at the sole ingestion point, including every fallback.
    if(kinds.value(s)=="close"&&!usQuoteReady(q)){note(s+" 時效拒收",q.value("date").toString()+"；要求 "+usQuoteTarget());return;}
    auto old=current.value(s).toMap();auto d=q.value("date").toString(),o=old.value("date").toString();if(!old.isEmpty()){if(d<o)return;if(d==o){if(!asiaQuoteTarget(s).isEmpty()&&old.value("daily_close").toBool()&&!q.value("daily_close").toBool())return;if(!asiaQuoteTarget(s).isEmpty()&&q.value("daily_close").toBool()&&!old.value("daily_close").toBool()){}else if(kinds.value(s)=="close"){if(old.value("daily_close").toBool()&&(!old.value("close_unconfirmed").toBool()||q.value("close_unconfirmed").toBool()||!q.value("daily_close").toBool()))return;
        if(!q.value("daily_close").toBool()&&old.value("market_ts").toLongLong()>=q.value("market_ts").toLongLong())return;}else if(old.value("market_ts").toLongLong()&&old.value("market_ts").toLongLong()>=q.value("market_ts").toLongLong())return;else if(s=="TWD=X"&&old.value("source")=="央行收盤"&&!q.value("market_ts").toLongLong())return;}}current[s]=q;auto prev=saved.value(s).toMap();if(d>=prev.value("date").toString()){
    const bool asia=!asiaQuoteTarget(s).isEmpty()||kinds.value(s)=="close";
    const bool same=d==prev.value("date").toString();
    const bool older=asia&&same&&((prev.value("daily_close").toBool()&&!q.value("daily_close").toBool())||
       (!q.value("daily_close").toBool()&&prev.value("market_ts").toLongLong()>q.value("market_ts").toLongLong()));
    if(!older)saved[s]=q;
}message=QString("下載 %1/%2｜多來源備援").arg(current.size()).arg(kinds.size());emit changed();}
void Market::enqueue(QString url,Callback cb,bool us){queue.enqueue({QUrl(url),std::move(cb),us});}
void Market::pump(){while(inflight<8&&!queue.isEmpty()){int ix=-1;for(int i=0;i<queue.size();++i)if(!queue[i].us||usBlocked||usInflight<3){ix=i;break;}if(ix<0)break;auto j=queue.takeAt(ix);if(j.us&&usBlocked)continue;QNetworkRequest req(j.url);req.setRawHeader("User-Agent","Mozilla/5.0 (Linux; Android 13) AppleWebKit/537.36 Chrome/131.0 Mobile Safari/537.36");req.setRawHeader("Accept","text/csv,application/json,text/html,*/*");if(j.url.host()=="www.investing.com"){req.setRawHeader("Accept","text/html,application/xhtml+xml,*/*");req.setRawHeader("Referer","https://finance.yahoo.com/");req.setRawHeader("Origin","https://finance.yahoo.com");req.setRawHeader("Cache-Control","no-cache");req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);}if(j.url.host()=="fred.stlouisfed.org")req.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);if(j.url.host()=="api.nasdaq.com"){req.setRawHeader("Accept","application/json");req.setRawHeader("Referer","https://www.nasdaq.com/");req.setRawHeader("Origin","https://www.nasdaq.com");}if(j.url.host()=="mis.twse.com.tw")req.setRawHeader("Referer","https://mis.twse.com.tw/stock/index.jsp");req.setTransferTimeout(j.url.host()=="fred.stlouisfed.org"?20000:9000);auto r=net.get(req);++inflight;if(j.us)++usInflight;auto deadline=new QTimer(r);deadline->setSingleShot(true);connect(deadline,&QTimer::timeout,r,&QNetworkReply::abort);deadline->start(j.url.host()=="fred.stlouisfed.org"?30000:15000);connect(r,&QNetworkReply::readyRead,r,[r](){if(r->bytesAvailable()>4000000)r->abort();});connect(r,&QNetworkReply::finished,this,[this,r,j,deadline](){deadline->stop();int code=r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();QString err=r->error()==QNetworkReply::NoError?QString():r->errorString();if(j.us&&(code==401||code==403||code==429))usBlocked=true;auto bytes=r->readAll();if(bytes.size()>4000000)err="資料過大";--inflight;if(j.us)--usInflight;j.cb(bytes,err,code);r->deleteLater();pump();});}if(inflight==0&&queue.isEmpty()&&active&&!stockQWebPending){if(auditing)finishAudit();else advance();}}
void Market::fred(QStringList syms,bool retry){auto map=cfg.value("FRED_SERIES").toMap();QStringList ids,wanted;for(auto s:syms)if(map.contains(s)&&!mainUSIndex(s)){ids<<map[s].toString();wanted<<s;}if(ids.isEmpty())return;QString url="https://fred.stlouisfed.org/graph/fredgraph.csv?id="+enc(ids.join(','))+"&cosd="+iso(now().toTimeZone(tw()).date().addDays(-20));enqueue(url,[this,map,wanted,retry](QByteArray b,QString err,int code){QString t=decode(b);for(auto s:wanted){QVariantMap q;if(err.isEmpty()){bool ref=cfg.value("FX_PAIRS").toMap().contains(s)||s=="^TNX"||s=="^N225";q=daily(s,csvPairs(t,map.value(s).toString()),ref?"FRED參考":"FRED日收盤",ref);if(s=="^N225"&&!q.isEmpty()){q["reference"]=false;q["daily_close"]=true;q["source"]="FRED日線";}merge(s,q);}if(q.isEmpty()&&!retry&&code!=401&&code!=403&&code!=429&&QStringList{"^DJI","^GSPC","^IXIC","^SOX","^VIX","^TNX","^N225"}.contains(s))fred({s},true);if(q.isEmpty()&&(retry||code==401||code==403||code==429))note(s+" FRED",err.isEmpty()?"無有效日線":err);}if(!err.isEmpty())note("FRED",err);});}
void Market::frank(){auto map=cfg.value("FX_PAIRS").toMap();QStringList codes;for(auto v:map)codes<<v.toList().value(0).toString();auto end=now().toTimeZone(tw()).date();enqueue("https://api.frankfurter.dev/v1/"+iso(end.addDays(-12))+".."+iso(end)+"?base=USD&symbols="+enc(codes.join(',')),[this,map](QByteArray b,QString e,int){auto p=json(b).toMap();if(!e.isEmpty()||p.value("base")!="USD"){note("Frankfurter",e.isEmpty()?"無有效 USD 匯率":e);return;}auto rates=p.value("rates").toMap();for(auto s:map.keys()){auto spec=map.value(s).toList();Pairs pairs;for(auto it=rates.begin();it!=rates.end();++it){double v=num(it.value().toMap().value(spec[0].toString()));if(positive(v))pairs.append({it.key(),QString::number(spec[1].toBool()?1/v:v,'g',16)});}merge(s,daily(s,pairs,"ECB參考匯率",true));}});}
void Market::twse(){enqueue("https://mis.twse.com.tw/stock/api/getStockInfo.jsp?ex_ch=tse_t00.tw&json=1&delay=0",[this](QByteArray b,QString e,int){if(e.isEmpty())for(auto item:json(b).toMap().value("msgArray").toList()){auto r=item.toMap();if(r.value("c")!="t00")continue;auto d=day(r.value("d").toString());auto t=QTime::fromString(r.value("t").toString(),"HH:mm:ss");auto q=snapshot("^TWII",num(r.value("z")),num(r.value("y")),QDateTime(d,t,tw()),"TWSE");if(!q.isEmpty()){merge("^TWII",q);return;}}note("TWSE",e.isEmpty()?"無有效加權指數":e);});}
void Market::special(){auto single=[this](QString s,QString id,QString source){enqueue("https://fred.stlouisfed.org/graph/fredgraph.csv?id="+id+"&cosd="+iso(now().toTimeZone(tw()).date().addDays(-30)),[this,s,id,source](QByteArray b,QString e,int){if(e.isEmpty())merge(s,daily(s,csvPairs(decode(b),id),source));else note(s,e);});};enqueue("https://cdn.cboe.com/api/global/us_indices/daily_prices/VIX_History.csv",[this,single](QByteArray b,QString e,int){auto q=e.isEmpty()?daily("^VIX",csvPairs(decode(b),"CLOSE"),"Cboe日收盤"):QVariantMap{};if(q.isEmpty())single("^VIX","VIXCLS","FRED/Cboe");else merge("^VIX",q);});enqueue("https://www.cbc.gov.tw/tw/lp-645-1-1-60.html",[this](QByteArray b,QString e,int){Pairs p;bool rates=false;if(e.isEmpty())for(auto r:htmlRows(decode(b))){bool header=false;for(auto c:r)if(clean(c).toUpper().contains("NTD/USD"))header=true;if(header){rates=true;continue;}if(rates&&r.size()==2)p.append({r[0],r[1]});}auto q=daily("TWD=X",p,"央行收盤");if(!q.isEmpty()){merge("TWD=X",q);return;}enqueue("https://cpx.cbc.gov.tw/api/OpenData/FTDOpenData_Day",[this](QByteArray b,QString e,int){Pairs p;std::function<void(QVariant)> walk=[&](QVariant v){if(v.metaType().id()==QMetaType::QVariantList){for(auto i:v.toList())walk(i);}else if(v.metaType().id()==QMetaType::QVariantMap){auto m=v.toMap();QVariantMap k;for(auto it=m.begin();it!=m.end();++it)k[clean(it.key()).toUpper()]=it.value();auto d=k.value("日期",k.value("DATE"));auto rate=k.value("NTD/USD");if(d.isValid()&&rate.isValid())p.append({d.toString(),rate.toString()});else for(auto i:m)walk(i);}};if(e.isEmpty())walk(json(b));auto q=daily("TWD=X",p,"央行收盤");if(q.isEmpty())note("央行",e.isEmpty()?"無有效匯率":e);else merge("TWD=X",q);});});}
void Market::usStocks(){
    if(usTrading(now().toTimeZone(ny())))return;
    QStringList symbols{"TSM","NVDA","UMC","ASX","AMD","MU","AVGO","MSFT","AAPL"};
    for(auto s:kinds.keys())if(kinds.value(s)=="close"&&!s.startsWith('^')&&!symbols.contains(s))symbols<<s;
    QStringList todo;for(auto s:symbols)if(kinds.value(s)=="close"&&!current.contains(s))todo<<s;
    usStocksNext(todo,usQuoteTarget());
}
void Market::usStocksNext(QStringList todo,QString target){
    if(todo.isEmpty()||target.isEmpty()||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return;
    auto s=todo.takeFirst();
    enqueue("https://www.cnyes.com/global/astock/pricechart.aspx?area=US&code="+enc(s),[this,s,todo,target](QByteArray b,QString e,int){
        auto q=e.isEmpty()?anueUS(s,decode(b)):QVariantMap{};
        if(target!=usQuoteTarget()||q.value("date").toString()!=target||!usQuoteReady(q)){note("鉅亨美股來源停止",s+" 無符合日期行情");return;}
        merge(s,q);usStocksNext(todo,target);
    },true);
}
void Market::cboeNext(){if(cboeAttempts>=3)return;QString s;QStringList priority{"^SOX","^GSPC","^IXIC","^DJI","^VIX"};for(auto k:missing())if(!priority.contains(k))priority<<k;for(auto k:priority)if(!current.contains(k)&&!mainUSIndex(k)&&(kinds.value(k)=="close"||k=="^VIX")&&!notes.contains("Cboe已試 "+k)){s=k;break;}if(s.isEmpty())return;auto code=cfg.value("CBOE_INDICES").toMap().value(s,s).toString();++cboeAttempts;notes<<"Cboe已試 "+s;enqueue("https://cdn.cboe.com/api/global/delayed_quotes/quotes/"+enc(code)+".json",[this,s](QByteArray b,QString e,int code){auto d=json(b).toMap().value("data").toMap();auto raw=d.value("last_trade_time").toString();auto dt=QDateTime::fromString(raw,Qt::ISODate);if(!dt.isValid())dt=QDateTime::fromString(raw,"yyyy-MM-dd HH:mm:ss");if(dt.isValid()&&!QRegularExpression("(Z|[+-]\\d\\d:?\\d\\d)$").match(raw).hasMatch())dt=QDateTime(dt.date(),dt.time(),ny());double p=num(d.value(kinds.value(s)=="close"?"close":"current_price"));if(!positive(p))p=num(d.value("current_price"));auto q=e.isEmpty()?snapshot(s,p,num(d.value("prev_day_close")),dt,"Cboe"):QVariantMap{};if(!q.isEmpty())merge(s,q);else note(s+" Cboe",e.isEmpty()?"無有效收盤報價":e);if(code!=401&&code!=403&&code!=429&&!e.contains("timed out",Qt::CaseInsensitive)&&!e.contains("Host",Qt::CaseInsensitive))cboeNext();});}
void Market::anueFallback(){auto todo=missing();struct Feed{QString url,mode;QStringList targets;};QList<Feed> f;for(auto pair:{qMakePair(QString("futures"),QString("ANUE_INDEX_FUTURES")),qMakePair(QString("asia"),QString("ANUE_ASIA"))}){QStringList targets;for(auto v:cfg.value(pair.second).toMap())if(todo.contains(v.toString()))targets<<v.toString();f.append({pair.first=="futures"?"https://www.cnyes.com/futures/indexftr2.aspx":"https://www.cnyes.com/global/gl_idx_c.asp?type=1",pair.first,targets});}if(todo.contains("^STI"))f.append({"https://www.cnyes.com/global/astock/html5chart.aspx?area=SG&code=STI","sti",{"^STI"}});for(auto x:f)if(!x.targets.isEmpty())enqueue(x.url,[this,x](QByteArray b,QString e,int){auto q=e.isEmpty()?anueTable(x.mode,decode(b),x.targets):QVariantMap{};if(q.isEmpty())note("鉅亨 "+x.mode,e.isEmpty()?"無近期有效收盤":e);for(auto s:q.keys())if(!current.contains(s))merge(s,q[s].toMap());});}
void Market::commodityFallback(){auto map=cfg.value("COMMODITY_FEEDS").toMap();QMap<QString,QStringList> urls;for(auto s:missing())if(map.contains(s))urls[map[s].toList().value(0).toString()]<<s;for(auto it=urls.begin();it!=urls.end();++it){auto syms=it.value();enqueue(it.key(),[this,syms](QByteArray b,QString e,int){for(auto s:syms){auto q=e.isEmpty()?commodity(s,decode(b)):QVariantMap{};if(q.isEmpty())note(s+" 鉅亨",e.isEmpty()?"無有效期貨收盤":e);else if(!current.contains(s))merge(s,q);}});}}

// Old history fallbacks must not overwrite the new freshness-gated index phase.
void Market::indexBackup(){}
QVariantMap Market::investingIndexClose(QString s,QString html,QString target)const{
    if(!mainUSIndex(s)||target.isEmpty()||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return {};
    const QMap<QString,QStringList> titles{{"^SOX",{"semiconductor"}},{"^IXIC",{"nasdaq composite"}},{"^GSPC",{"s&p 500","s&p500"}},{"^DJI",{"dow jones"}}};
    auto title=QRegularExpression("<title[^>]*>(.*?)</title>",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).match(html);
    auto name=QTextDocumentFragment::fromHtml(title.captured(1)).toPlainText().toLower();
    bool identity=false;for(auto p:titles.value(s))if(name.contains(p))identity=true;
    if(!title.hasMatch()||!identity)return {};
    // Port the phone-tested R6 dated table parser. Inspect dates before prices.
    int di=-1,pi=-1;QMap<QDate,QString> dated;
    for(auto row:htmlRows(html)){
        QStringList labels;for(auto cell:row)labels<<cell.simplified().toLower();
        if(labels.contains("date")){
            di=labels.indexOf("date");pi=-1;
            for(int i=0;i<labels.size();++i)if(labels[i]=="price"||labels[i]=="close"||labels[i].startsWith("close close price")){pi=i;break;}
            continue;
        }
        if(di<0||pi<0||row.size()<=qMax(di,pi))continue;
        auto d=day(row[di]);if(d.isValid())dated[d]=row[pi];
    }
    auto d=day(target);if(dated.isEmpty()||dated.lastKey()!=d)return {};
    auto prev=d.addDays(-1);while(usClosed(prev))prev=prev.addDays(-1);
    auto p=num(dated.value(d)),v=num(dated.value(prev));if(!positive(p)||!positive(v))return {};
    return {{"symbol",s},{"date",target},{"prev_date",iso(prev)},{"price",p},{"previous",v},{"change",p-v},{"pct",(p/v-1)*100},{"source","Investing日線參考"},{"daily_close",true},{"close_unconfirmed",true}};
}
void Market::investingIndicesNext(QStringList todo,QString target){
    if(todo.isEmpty()||target.isEmpty()||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return;
    auto s=todo.takeFirst();
    enqueue("https://www.investing.com/indices/"+investingIndexPaths.value(s)+"-historical-data",[this,s,todo,target](QByteArray b,QString e,int){
        auto q=e.isEmpty()?investingIndexClose(s,decode(b),target):QVariantMap{};
        if(q.isEmpty())note("Investing指數",s+" 日期／數值不符 "+target);else merge(s,q);
        investingIndicesNext(todo,target);
    });
}
QVariantMap Market::nasdaqOverview(QString s,QString html,QString target)const{
    if((s!="^SOX"&&s!="^IXIC")||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return {};
    auto flags=QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption;
    html.remove(QRegularExpression("<(?:script|style)\\b[^>]*>.*?</(?:script|style)\\s*>",flags));
    // Insert a separator at element boundaries, as the R6 VisibleText parser does.
    html.replace(QRegularExpression("<[^>]+>")," ");
    auto t=QTextDocumentFragment::fromHtml(html).toPlainText().simplified();
    auto name=s=="^SOX"?QString("PHLX Semiconductor SOX"):QString("NASDAQ Composite COMP");
    auto m=QRegularExpression(QRegularExpression::escape(name)+R"(\s+DATA AS OF\s+(\d{1,2}/\d{1,2}/\d{4}))",flags).match(t);
    if(!m.hasMatch()||day(m.captured(1))!=day(target))return {};
    auto tail=t.mid(m.capturedEnd());
    QString n=R"(([+−-]?[0-9][0-9,]*(?:\.[0-9]+)?))";
    auto v=QRegularExpression("^\\s*"+n+"\\s+"+n+"\\s+"+n+"\\s*%").match(tail);
    auto old=QRegularExpression("Previous Close\\s+"+n,flags).match(tail);
    if(!v.hasMatch()||!old.hasMatch())return {};
    double p=num(v.captured(1)),prev=num(old.captured(1)),ch=num(v.captured(2)),pct=num(v.captured(3));
    if(!positive(p)||!positive(prev)||!std::isfinite(ch)||!std::isfinite(pct))return {};
    double calc=p-prev,pc=calc/prev*100;
    return {{"symbol",s},{"date",target},{"prev_date","來源昨收"},{"price",p},{"previous",prev},{"change",calc},{"pct",pc},{"source","Nasdaq指數參考"},{"daily_close",true},{"close_unconfirmed",true},{"consistent",std::abs(calc-ch)<=.05&&std::abs(pc-pct)<=.015}};
}
void Market::nasdaqIndicesNext(QStringList todo,QString target){
    if(todo.isEmpty()||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return;
    auto s=todo.takeFirst();auto code=s=="^SOX"?"SOX":"COMP";
    enqueue("https://indexes.nasdaq.com/Index/Overview/"+QString(code),[this,s,todo,target](QByteArray b,QString e,int){
        auto q=e.isEmpty()?nasdaqOverview(s,decode(b),target):QVariantMap{};
        if(q.isEmpty()){note("Nasdaq指數驗證",s+" 日期或報價缺漏");nasdaqIndicesNext(todo,target);return;}
        if(current.contains(s)){
            auto a=current.value(s).toMap();
            bool same=std::abs(num(a.value("price"))-num(q.value("price")))<=.05000001&&std::abs(num(a.value("previous"))-num(q.value("previous")))<=.05000001;
            auditResults[s]=same?"價格近似；收盤時點待核":"價格差異待核";
        }
        if(!q.value("consistent").toBool()){note("Nasdaq指數驗證停止",s+" 原站漲跌欄位矛盾");auditResults[s]=auditResults.value(s,"未交叉驗證").toString()+"｜原站漲跌不一致";nasdaqIndicesNext(todo,target);return;}
        if(!current.contains(s))merge(s,q);
        nasdaqIndicesNext(todo,target);
    });
}
Market::Pairs Market::historyTable(QString html,QString valueName){
    Pairs out; int di=-1,vi=-1;
    for(auto row:htmlRows(html)){
        QStringList labels; for(auto cell:row)labels<<clean(cell).toLower();
        int nd=labels.indexOf("date"),nv=labels.indexOf(clean(valueName).toLower());
        if(nd>=0&&nv>=0){di=nd;vi=nv;continue;}
        if(di<0||vi<0)continue;
        if(row.size()<=qMax(di,vi)||!day(row[di]).isValid()){di=vi=-1;continue;}
        if(positive(num(row[vi])))out.append({row[di],row[vi]});
        if(labels.size()==6&&labels[3]!="date"&&di==0&&vi==1&&day(row[3]).isValid()&&positive(num(row[4])))out.append({row[3],row[4]});
    }
    return out;
}
bool Market::isTaiwanDR(QString s)const{
    for(auto item:pages().value(3).toList().value(3).toList())
        if(item.toList().value(1).toString()==s)return true;
    return false;
}
static QString stockAnalysisHistory(QString s){
    if(s=="AUOTY"||s=="DLELY")return "https://stockanalysis.com/quote/otc/"+s+"/history/";
    return "https://stockanalysis.com/stocks/"+s.toLower()+"/history/";
}
QVariantMap Market::stockAnalysisClose(QString s,QString html,QString target)const{
    if(kinds.value(s)!="close"||s.startsWith('^')||target.isEmpty())return {};
    auto d=day(target);if(!d.isValid()||d!=expectedUS(now().toTimeZone(ny())))return {};
    // The page heading may be a company name (e.g. TSMC); use the ticker
    // in the document title or market label rather than assuming h1 is ticker.
    auto title=QRegularExpression("<title\\b[^>]*>(.*?)</title\\s*>",QRegularExpression::CaseInsensitiveOption|QRegularExpression::DotMatchesEverythingOption).match(html);
    auto ticker=QRegularExpression("(?<![A-Z0-9])"+QRegularExpression::escape(s)+"(?![A-Z0-9])",QRegularExpression::CaseInsensitiveOption);
    if(!title.hasMatch()||!ticker.match(QTextDocumentFragment::fromHtml(title.captured(1)).toPlainText()).hasMatch())return {};
    if((s=="AUOTY"||s=="DLELY")&&now()<QDateTime(d,usEnd(d),ny()).addSecs(20*60))return {};
    auto q=daily(s,historyTable(html,"Close"),"StockAnalysis日收盤");
    auto prev=d.addDays(-1);while(usClosed(prev))prev=prev.addDays(-1);
    if(q.value("date").toString()!=target||q.value("prev_date").toString()!=iso(prev))return {};
    return q;
}
void Market::stockAnalysisPrimaryStocks(){
    const QString target=usQuoteTarget();
    if(target.isEmpty()||usTrading(now().toTimeZone(ny())))return;
    QStringList order{"TSM","NVDA","UMC","ASX","MU","AMD","AVGO","MSFT","AAPL","META","CHT","IMOS"};
    for(auto s:kinds.keys())if(kinds.value(s)=="close"&&!s.startsWith('^')&&s!="AUOTY"&&s!="DLELY"&&!order.contains(s))order<<s;
    QStringList todo;for(auto s:order)if(kinds.value(s)=="close"&&!current.contains(s))todo<<s;
    for(auto s:QStringList{"AUOTY","DLELY"})if(!current.contains(s))todo<<s;
    stockAnalysisNext(todo,target);
}
void Market::stockAnalysisNext(QStringList todo,QString target){
    if(todo.isEmpty()||target!=usQuoteTarget()||usTrading(now().toTimeZone(ny())))return;
    auto s=todo.takeFirst();
    enqueue(stockAnalysisHistory(s),[this,s,todo,target](QByteArray b,QString e,int){
        auto q=e.isEmpty()?stockAnalysisClose(s,decode(b),target):QVariantMap{};
        if(q.isEmpty()||!usQuoteReady(q)){note("StockAnalysis來源停止",s+" 無符合日期收盤 "+target);return;}
        merge(s,q);stockAnalysisNext(todo,target);
    });
}
void Market::lastChance(){
    // Never overwrite successful providers. Do not change HTTPS redirect policy.
    auto addDaily=[this](QString s,QString url,QString column,QString source,bool ref=false){
        if(current.contains(s))return;
        enqueue(url,[this,s,column,source,ref](QByteArray b,QString e,int){
            auto q=e.isEmpty()?daily(s,historyTable(decode(b),column),source,ref):QVariantMap{};
            if(!q.isEmpty()&&!current.contains(s))merge(s,q);
            else if(!current.contains(s))note(s+" "+source,e.isEmpty()?"無有效歷史收盤欄位":e);
        });
    };
    const QMap<QString,QString> ix{{"^SOX","SOX"},{"^GSPC","SPX"},{"^IXIC","COMP"},{"^DJI","DJI"}};
    for(auto it=ix.cbegin();it!=ix.cend();++it){
        auto s=it.key();if(mainUSIndex(s)||current.contains(s))continue;
        auto end=now().toTimeZone(ny()).date();
        enqueue("https://api.nasdaq.com/api/quote/"+it.value()+"/historical?assetclass=index&fromdate="+iso(end.addDays(-15))+"&todate="+iso(end)+"&limit=20",[this,s](QByteArray b,QString e,int){
            Pairs pairs;
            if(e.isEmpty()){
                auto d=json(b).toMap().value("data").toMap();
                auto rows=d.value("tradesTable").toMap().value("rows").toList();
                for(auto v:rows){auto r=v.toMap();auto ds=r.value("date").toString(),p=r.value("close").toString();p.remove(QChar(0x24));if(day(ds).isValid()&&positive(num(p)))pairs.append({ds,p});}
            }
            auto q=daily(s,pairs,"Nasdaq歷史收盤");
            if(!q.isEmpty()&&!current.contains(s))merge(s,q);
            else if(!current.contains(s))note(s+" Nasdaq",e.isEmpty()?"無有效歷史指數":e);
        });
    }
    // R18: exact benchmark pages, only for previously missing indices.
    
    addDaily("^STI","https://www.investing.com/indices/singapore-straits-time-historical-data","Price","Investing海峽指數收盤參考");
    addDaily("^STI","https://m.stockq.org/index/FSSTI.php?layout=legacy","Price","StockQ海峽日收盤");
    addDaily("CNH=X","https://www.investing.com/currencies/usd-cnh-historical-data","Price","Investing離岸匯率參考",true);
    if(!current.contains("^TWII")){
        auto today=now().toTimeZone(tw()).date();auto date=QDate(today.year(),today.month(),1);
        auto getMonth=[this](QDate m,Pairs previous){
            enqueue("https://www.twse.com.tw/rwd/zh/afterTrading/FMTQIK?date="+m.toString("yyyyMMdd")+"&response=json",[this,previous](QByteArray b,QString e,int){
                Pairs pairs=previous;
                if(e.isEmpty()){
                    auto root=json(b).toMap();auto fields=root.value("fields").toStringList();
                    int di=fields.indexOf("日期"),vi=fields.indexOf("發行量加權股價指數");
                    if(di>=0&&vi>=0)for(auto item:root.value("data").toList()){auto row=item.toList();if(row.size()>qMax(di,vi))pairs.append({row[di].toString(),row[vi].toString()});}
                }
                auto q=daily("^TWII",pairs,"TWSE官方收盤");
                if(!q.isEmpty()&&!current.contains("^TWII"))merge("^TWII",q);
                else if(!current.contains("^TWII"))note("TWSE盤後",e.isEmpty()?"不足有效收盤日":e);
            });
        };
        // Current month normally has at least two sessions; previous month is only used at the month boundary.
        enqueue("https://www.twse.com.tw/rwd/zh/afterTrading/FMTQIK?date="+date.toString("yyyyMMdd")+"&response=json",[this,date,getMonth](QByteArray b,QString e,int){
            Pairs pairs;
            if(e.isEmpty()){
                auto root=json(b).toMap();auto fields=root.value("fields").toStringList();
                int di=fields.indexOf("日期"),vi=fields.indexOf("發行量加權股價指數");
                if(di>=0&&vi>=0)for(auto item:root.value("data").toList()){auto row=item.toList();if(row.size()>qMax(di,vi))pairs.append({row[di].toString(),row[vi].toString()});}
            }
            auto q=daily("^TWII",pairs,"TWSE官方收盤");
            if(!q.isEmpty()&&!current.contains("^TWII"))merge("^TWII",q);
            else getMonth(date.addMonths(-1),pairs);
        });
    }
    if(!current.contains("^TNX")){
        auto year=now().toTimeZone(ny()).date().year();
        enqueue("https://home.treasury.gov/resource-center/data-chart-center/interest-rates/daily-treasury-rates.csv/"+QString::number(year)+"/all?type=daily_treasury_yield_curve&field_tdr_date_value="+QString::number(year)+"&page&_format=csv",[this](QByteArray b,QString e,int){
            auto q=e.isEmpty()?daily("^TNX",csvPairs(decode(b),"10 Yr"),"美國財政部參考殖利率",true):QVariantMap{};
            if(!q.isEmpty()&&!current.contains("^TNX"))merge("^TNX",q);
            else if(!current.contains("^TNX"))note("美國財政部",e.isEmpty()?"無10年期欄位":e);
        });
    }
    if(!current.contains("HG=F")){
        enqueue("https://www.cnyes.com/fc/index7stockprice2.asp?fileType=13&pagetype=metal&subtype=metal",[this](QByteArray b,QString e,int){
            QVariantMap best;
            if(e.isEmpty())for(auto row:htmlRows(decode(b))){
                if(row.size()<7||clean(row[0])!="連續月紐約高級銅"||clean(row[1])!="COMEX"||clean(row[2])!="美分/磅")continue;
                auto q=anueRow("HG=F",row[3],row[4],row[5],row[6]);
                if(!q.isEmpty()&&q.value("date").toString()>best.value("date").toString()){q["source"]="鉅亨COMEX銅期貨原報價";best=q;}
            }
            if(!best.isEmpty()&&!current.contains("HG=F"))merge("HG=F",best);
            else if(!current.contains("HG=F"))note("HG=F 鉅亨",e.isEmpty()?"無精確期貨收盤欄位":e);
        });
    }
}


QString Market::unit(QString s,QVariantMap q)const{
    if(s=="^TNX")return "% 殖利率（漲跌為百分點）";
    if(s=="HG=F")return "銅期貨（約美元/磅；來源單位與合約待核）";
    if(s=="GC=F")return "美元/金衡盎司";
    if(s=="CL=F"||s=="BRENT")return "美元/桶";
    if(s=="TWD=X")return "TWD/USD（每美元台幣）";
    if(s=="EURUSD=X")return "USD/EUR（每歐元美元）";
    if(s=="GBPUSD=X")return "USD/GBP（每英鎊美元）";
    if(s=="AUDUSD=X")return "USD/AUD（每澳幣美元）";
    if(s.endsWith("=X"))return s.section('=',0,0)+" per USD";
    if(s.startsWith('^')||s.endsWith("=F")||s=="DX-Y.NYB"||s.endsWith(".SS")||s.endsWith(".SZ"))return "指數點";
    return "USD";
}
QString Market::structural(QString s,QVariantMap q)const{
    if(q.isEmpty()||q.contains("error"))return "缺資料";
    if(q.value("symbol").toString()!=s)return "代號錯誤";
    auto d=day(q.value("date").toString());auto pd=day(q.value("prev_date").toString());
    auto today=now().toTimeZone(kinds.value(s)=="close"?ny():tw()).date();
    if(!d.isValid()||d.dayOfWeek()>5||d>today)return "日期異常";
    if(pd.isValid()&&(pd>=d||pd.daysTo(d)>10))return "昨收日期異常";
    double p=num(q.value("price")),prev=num(q.value("previous")),ch=num(q.value("change")),pct=num(q.value("pct"));
    if(!positive(p)||!positive(prev)||!std::isfinite(ch)||!std::isfinite(pct))return "無效數值";
    if(std::abs((p-prev)-ch)>qMax(0.000001,std::abs(p)*1e-9)||std::abs((p/prev-1)*100-pct)>0.001)return "漲跌計算錯誤";
    if(q.value("source").toString().isEmpty())return "未標來源";

    if(s=="^TNX"&&p>30)return "殖利率單位待核";
    auto expected=today;
    auto completed=[this](QTimeZone zone,QTime cutoff){
        auto local=now().toTimeZone(zone);auto date=local.date();
        if(local.time()<cutoff)date=date.addDays(-1);
        while(date.dayOfWeek()>5)date=date.addDays(-1);
        return date;
    };
    auto asia=asiaQuoteTarget(s);
    if(kinds.value(s)=="close"){
        expected=day(usQuoteTarget());
        if(!expected.isValid())return "美股交易日曆待更新";
        if(d!=expected)return "美股日期待核（舊行情）";
        if(q.value("snapshot").toBool())return usQuoteReady(q)?"美股報價參考（非正式收盤）":"美股報價時間待核";
        if(!usQuoteReady(q))return "美股收盤待核";
        if(q.value("close_unconfirmed").toBool())return "日期通過｜正式收盤待核";
    }else if(s=="^VIX"){
        expected=expectedUS(now().toTimeZone(ny()));
        if(!expected.isValid())return "美股交易日曆待更新";
        if(d>expected)return "尚未完成收盤日期";
    }else if(!asia.isEmpty()){
        expected=day(asia);
    }else if(s=="TWD=X"){
        expected=completed(tw(),QTime(17,0));
    }else if(q.value("source").toString().startsWith("ECB")){
        expected=completed(QTimeZone("Europe/Frankfurt"),QTime(16,0));
    }else if(s=="^TNX"){
        expected=completed(ny(),QTime(18,0));
    }else{
        // Futures/FX sessions and settlement times depend on the provider.
        // A previous weekday is a minimum freshness check, not a settlement certification.
        expected=today.addDays(-1);
    }
    while(expected.dayOfWeek()>5)expected=expected.addDays(-1);
    if(d<expected)return "日期待核（可能休市或延遲）";
    if(s=="HG=F")return "銅報價單位與合約待核";
    if(q.value("snapshot").toBool())return "快照非正式收盤待核";
    return "內部檢查通過";
}
void Market::compareAudit(QString s,QVariantMap q,QString source){
    auto a=current.value(s).toMap();
    if(a.isEmpty()||a.contains("error"))return;
    if(kinds.value(s)=="close"&&a.value("snapshot").toBool()){auditResults[s]="盤中／待核報價｜不與歷史收盤比較";return;}
    if(q.isEmpty()){auditResults[s]="未交叉驗證｜"+source+" 無有效行情";return;}
    if(q.value("date")!=a.value("date")){auditResults[s]="日期不同待核｜"+source+" "+q.value("date").toString();return;}
    double p=num(a.value("price")),prev=num(a.value("previous")),rp=num(q.value("price")),rv=num(q.value("previous"));
    if(!positive(p)||!positive(prev)||!positive(rp)||!positive(rv)){auditResults[s]="未交叉驗證｜數值無效";return;}
    double tol=s.endsWith("=X")?qMax(0.0001,std::abs(rp)*0.00015):qMax(0.025,std::abs(rp)*0.000005);
    double ptol=s.endsWith("=X")?qMax(0.0001,std::abs(rv)*0.00015):qMax(0.025,std::abs(rv)*0.000005);
    QString values=QString("｜%1：收盤 %2，昨收 %3").arg(source,QString::number(rp,'g',13),QString::number(rv,'g',13));
    auto pd=day(a.value("prev_date").toString()),rd=day(q.value("prev_date").toString());
    if(pd.isValid()&&rd.isValid()&&pd!=rd){auditResults[s]="昨收日期不同待核"+values;return;}
    auditResults[s]=(std::abs(p-rp)<=tol&&std::abs(prev-rv)<=ptol?"雙來源數值吻合":"雙來源數值不一致")+values;
}
QString Market::auditReport()const{
    QStringList report;int valid=0,matched=0,conflicts=0,unverified=0;
    for(auto s:kinds.keys()){
        auto q=current.value(s).toMap();auto local=structural(s,q);
        if(local=="內部檢查通過")++valid;
        QString cross=auditResults.value(s,"未交叉驗證").toString();
        if(cross.startsWith("雙來源數值吻合")||cross.startsWith("官方原值吻合"))++matched;
        else if(cross.contains("不一致"))++conflicts;
        else ++unverified;
        report<<QString("%1 | 日期 %2 | 昨收日 %3 | 價 %4 | 昨收 %5 | 漲跌 %6 | 漲幅 %7% | %8 | %9 | %10 | %11")
            .arg(s,q.value("date").toString(),q.value("prev_date").toString(),
                 q.value("price").isValid()?QString::number(q.value("price").toDouble(),'g',13):"--",
                 q.value("previous").isValid()?QString::number(q.value("previous").toDouble(),'g',13):"--",
                 q.value("change").isValid()?QString::number(q.value("change").toDouble(),'g',13):"--",
                 q.value("pct").isValid()?QString::number(q.value("pct").toDouble(),'f',4):"--",
                 unit(s,q),q.value("source").toString()).arg(local,cross);
    }
    report.prepend(QString("PreMarket R20.14 全部 %1 筆驗證報表｜%2\n內部通過 %3｜外部吻合 %4｜不一致 %5｜待核 %6\n外部驗證：%7。外部吻合不代表交易所認證；休市、定盤與期貨時點不同須另核。").arg(kinds.size()).arg(now().toTimeZone(tw()).toString("yyyy-MM-dd HH:mm:ss")).arg(valid).arg(matched).arg(conflicts).arg(unverified).arg(auditing?"進行中":auditResults.isEmpty()?"尚無交叉驗證結果":"已有交叉驗證結果"));
    return report.join('\n');
}
void Market::copyAudit()const{if(auto cb=QGuiApplication::clipboard())cb->setText(auditReport());}
void Market::verify(){
    if(active||!done)return;
    auditResults.clear();auditing=true;active=true;message="驗證中｜不更動已下載行情";emit changed();
    auto end=now().toTimeZone(ny()).date();
    for(auto s:kinds.keys()){
        auto a=current.value(s).toMap();if(a.contains("error")||a.isEmpty()||s.startsWith('^')||kinds.value(s)!="close")continue;
        if(a.value("snapshot").toBool()){auditResults[s]="盤中／待核報價｜不與歷史收盤比較";continue;}
        if(a.value("source").toString().startsWith("StockAnalysis")){
            enqueue("https://api.nasdaq.com/api/quote/"+enc(s)+"/historical?assetclass=stocks&fromdate="+iso(end.addDays(-15))+"&todate="+iso(end)+"&limit=20",[this,s](QByteArray b,QString e,int){
                Pairs p;if(e.isEmpty())for(auto v:json(b).toMap().value("data").toMap().value("tradesTable").toMap().value("rows").toList()){auto r=v.toMap();auto v0=r.value("close").toString();v0.remove(QChar(0x24));p.append({r.value("date").toString(),v0});}
                compareAudit(s,daily(s,p,"Nasdaq"),"Nasdaq");
            });
        }else{
            enqueue(stockAnalysisHistory(s),[this,s](QByteArray b,QString e,int){compareAudit(s,e.isEmpty()?daily(s,historyTable(decode(b),"Close"),"StockAnalysis"):QVariantMap{},"StockAnalysis");});
        }
    }
    // Cash indices only. Never compare a futures row with a cash-index row.
    const QMap<QString,QString> names{{"^TWII","台灣加權"},{"^N225","日經225"},{"^KS11","韓國"},{"^HSI","香港恆生"},{"^HSCE","香港國企"},{"000001.SS","上海綜合"},{"399001.SZ","深證成指"},{"^STI","新加坡"},{"^AXJO","澳洲股市"},{"^DJI","道瓊工業"},{"^GSPC","S&P500"},{"^IXIC","NASDAQ"},{"^SOX","費城半導體"}};
    QMap<QString,QStringList> dates;for(auto s:names.keys()){auto q=current.value(s).toMap();if(!q.contains("error")&&day(q.value("date").toString()).isValid())dates[q.value("date").toString()]<<s;}
    for(auto it=dates.cbegin();it!=dates.cend();++it){
        auto d=day(it.key());auto syms=it.value();
        enqueue("https://www.stockq.org/stock/history/"+d.toString("yyyy/MM/yyyyMMdd")+"_tc.php",[this,d,syms,names](QByteArray b,QString e,int){
            auto rows=e.isEmpty()?htmlRows(decode(b)):Rows{};
            for(auto s:syms){
                QVariantMap q;for(auto row:rows){if(row.size()!=5||clean(row[0])!=names.value(s)||clean(row[4])!=d.toString("MM/dd"))continue;
                    auto p=num(row[1]),ch=num(row[2]),pct=num(row[3]),prev=p-ch;
                    if(!positive(p)||!positive(prev)||!std::isfinite(pct)||std::abs(ch/prev*100-pct)>.08)continue;
                    q={{"date",iso(d)},{"price",p},{"previous",prev}};break;}
                compareAudit(s,q,"StockQ現貨歷史");
            }
        });
    }
    // Recalculate reference exchange rates from official ECB EUR-based XML.
    enqueue("https://www.ecb.europa.eu/stats/eurofxref/eurofxref-hist-90d.xml",[this](QByteArray b,QString e,int){
        QMap<QString,QMap<QString,double>> rates;
        if(e.isEmpty()){
            QXmlStreamReader xml(b);QString date;
            while(!xml.atEnd()){xml.readNext();if(!xml.isStartElement()||xml.name()!=QStringLiteral("Cube"))continue;auto at=xml.attributes();if(at.hasAttribute("time"))date=at.value("time").toString();if(at.hasAttribute("currency")&&at.hasAttribute("rate")&&day(date).isValid()){auto v=num(at.value("rate").toString());if(positive(v))rates[date][at.value("currency").toString()]=v;}}
        }
        auto fx=cfg.value("FX_PAIRS").toMap();
        for(auto s:fx.keys()){
            if(!current.value(s).toMap().value("source").toString().startsWith("ECB"))continue;
            auto spec=fx[s].toList();Pairs p;for(auto it=rates.cbegin();it!=rates.cend();++it){double usd=it.value().value("USD"),foreign=spec[0].toString()=="EUR"?1.0:it.value().value(spec[0].toString());if(!positive(usd)||!positive(foreign))continue;double v=spec[1].toBool()?usd/foreign:foreign/usd;p.append({it.key(),QString::number(v,'g',16)});}
            compareAudit(s,daily(s,p,"ECB官方",true),"ECB官方原始定盤換算");
            auto val=auditResults.value(s).toString();if(val.startsWith("雙來源數值吻合"))auditResults[s]=val.replace("雙來源數值吻合","官方原值吻合");
        }
    });
    pump();
}
void Market::finishAudit(){
    active=false;auditing=false;message=QString("驗證完成｜%1 筆報表").arg(kinds.size());emit changed();
}

void Market::refreshStaleUS(){}
// Last-resort only: preserve all successful R20 quotes and original providers.
QVariantMap Market::yahooIndexClose(QString s,QByteArray bytes,QString target)const{
    if(kinds.value(s)!="close")return {};
    auto chart=json(bytes).toMap().value("chart").toMap();
    auto r=chart.value("result").toList().value(0).toMap();
    auto meta=r.value("meta").toMap();
    if(meta.value("symbol").toString()!=s||meta.value("exchangeTimezoneName").toString()!="America/New_York")return {};
    auto d=day(target);
    if(!d.isValid()||d!=expectedUS(now().toTimeZone(ny())))return {};
    auto t=QDateTime::fromSecsSinceEpoch(meta.value("regularMarketTime").toLongLong(),ny());
    if(!t.isValid()||t>now().addSecs(90))return {};
    if(s=="AUOTY"||s=="DLELY"){
        // OTC can have its last trade well before the close; only accept a
        // same-session trade after the delayed daily bar has had time to settle.
        if(t.date()!=d||t.time()<QTime(9,30)||t.time()>usEnd(d)||now()<QDateTime(d,usEnd(d),ny()).addSecs(20*60))return {};
    }else if(t<QDateTime(d,usEnd(d),ny()).addSecs(-60))return {};
    auto stamps=r.value("timestamp").toList();
    auto prices=r.value("indicators").toMap().value("quote").toList().value(0).toMap().value("close").toList();
    if(stamps.size()!=prices.size())return {};
    Pairs pairs;
    for(qsizetype i=0;i<stamps.size();++i){
        auto stamp=QDateTime::fromSecsSinceEpoch(stamps[i].toLongLong(),ny());
        double p=num(prices[i]);if(stamp.isValid()&&stamp.date()<=d&&positive(p))pairs.append({iso(stamp.date()),QString::number(p,'g',16)});
    }
    auto q=daily(s,pairs,(s=="AUOTY"||s=="DLELY")?"Yahoo Finance OTC日收盤":"Yahoo Finance日收盤");
    auto prev=d.addDays(-1);while(usClosed(prev))prev=prev.addDays(-1);
    if(q.value("date").toString()!=target||q.value("prev_date").toString()!=iso(prev))return {};
    return q;
}
// Yahoo daily bars supply the previous trading close; meta supplies the latest
// regular-session trade, never an extended-hours price.
QVariantMap Market::yahooUSQuote(QString s,QByteArray bytes) const{
    if(kinds.value(s)!="close")return {};
    auto target=day(usQuoteTarget());
    if(!target.isValid())return {};
    auto r=json(bytes).toMap().value("chart").toMap().value("result").toList().value(0).toMap();
    auto m=r.value("meta").toMap();
    if(m.value("symbol").toString()!=s||m.value("exchangeTimezoneName").toString()!="America/New_York")return {};
    auto ts=QDateTime::fromSecsSinceEpoch(m.value("regularMarketTime").toLongLong(),ny());
    if(ts.date()!=target||ts.time()<QTime(9,30)||ts.time()>usEnd(target)||ts>now().addSecs(90))return {};
    auto prior=target.addDays(-1);while(usClosed(prior))prior=prior.addDays(-1);
    auto stamps=r.value("timestamp").toList();
    auto prices=r.value("indicators").toMap().value("quote").toList().value(0).toMap().value("close").toList();
    if(stamps.size()!=prices.size())return {};
    double prev=NaN;
    for(qsizetype i=0;i<stamps.size();++i){
        auto d=QDateTime::fromSecsSinceEpoch(stamps[i].toLongLong(),ny()).date();
        if(d==prior&&positive(num(prices[i])))prev=num(prices[i]);
    }
    double p=num(m.value("regularMarketPrice"));
    if(!positive(p)||!positive(prev))return {};
    return {{"symbol",s},{"price",p},{"previous",prev},{"change",p-prev},{"pct",(p/prev-1)*100},{"date",iso(target)},{"prev_date",iso(prior)},{"source","Yahoo Finance美股報價（可能延遲）"},{"snapshot",true},{"reference",true},{"market_ts",ts.toSecsSinceEpoch()}};
}
// Local-session freshness for Asia. Weekdays are a provisional expectation:
 // exchange-specific holidays/suspensions may legitimately leave an older close.
static QPair<QByteArray,QTime> asiaSession(const QString &s){
    if(s=="^TWII")return {"Asia/Taipei",QTime(13,30)};
    if(s=="^N225")return {"Asia/Tokyo",QTime(15,30)};
    if(s=="^KS11")return {"Asia/Seoul",QTime(15,30)};
    if(s=="^HSI"||s=="^HSCE")return {"Asia/Hong_Kong",QTime(16,0)};
    if(s=="000001.SS"||s=="399001.SZ")return {"Asia/Shanghai",QTime(15,0)};
    if(s=="^STI")return {"Asia/Singapore",QTime(17,0)};
    if(s=="^AXJO")return {"Australia/Sydney",QTime(16,0)};
    return {};
}
QString Market::asiaQuoteTarget(QString s)const{
    auto spec=asiaSession(s);
    if(spec.first.isEmpty())return {};
    auto local=now().toTimeZone(QTimeZone(spec.first));
    QTime start=s=="^AXJO"?QTime(10,0):
        (s=="^HSI"||s=="^HSCE"||s=="000001.SS"||s=="399001.SZ")?QTime(9,30):QTime(9,0);
    if(local.date().dayOfWeek()<=5&&local.time()>=start)return iso(local.date());
    return asiaExpected(s);
}
QString Market::asiaExpected(QString s)const{
    auto spec=asiaSession(s);
    if(spec.first.isEmpty())return {};
    QTimeZone zone(spec.first);
    if(!zone.isValid())return {};
    auto local=now().toTimeZone(zone);auto d=local.date();
    if(local.time()<spec.second)d=d.addDays(-1);
    while(d.dayOfWeek()>5)d=d.addDays(-1);
    return iso(d);
}
QVariantMap Market::yahooAsiaClose(QString s,QByteArray bytes,QString target)const{
    auto spec=asiaSession(s);
    if(spec.first.isEmpty()||s=="^TWII"||target.isEmpty()||target!=asiaExpected(s))return {};
    QTimeZone zone(spec.first);
    auto r=json(bytes).toMap().value("chart").toMap().value("result").toList().value(0).toMap();
    auto meta=r.value("meta").toMap();
    if(meta.value("symbol").toString()!=s||meta.value("exchangeTimezoneName").toString()!=QString::fromUtf8(spec.first))return {};
    auto d=day(target);
    auto t=QDateTime::fromSecsSinceEpoch(meta.value("regularMarketTime").toLongLong(),zone);
    if(!d.isValid()||!t.isValid()||t<QDateTime(d,spec.second,zone).addSecs(-60)||t>now().addSecs(90))return {};
    auto stamps=r.value("timestamp").toList();
    auto prices=r.value("indicators").toMap().value("quote").toList().value(0).toMap().value("close").toList();
    if(stamps.size()!=prices.size())return {};
    QMap<QDate,double> values;
    for(qsizetype i=0;i<stamps.size();++i){
        auto date=QDateTime::fromSecsSinceEpoch(stamps[i].toLongLong(),zone).date();auto p=num(prices[i]);
        if(date.isValid()&&date<=d&&date.dayOfWeek()<=5&&positive(p))values[date]=p;
    }
    if(values.size()<2||values.lastKey()!=d)return {};
    auto it=values.constEnd();--it;double p=it.value();--it;auto prevDate=it.key();double prev=it.value();
    if(prevDate.daysTo(d)>10)return {};
    return {{"symbol",s},{"price",p},{"previous",prev},{"change",p-prev},{"pct",(p/prev-1)*100},{"date",target},{"prev_date",iso(prevDate)},{"source","Yahoo Finance日收盤"},{"daily_close",true},{"reference",false}};
}
QVariantMap Market::yahooAsiaQuote(QString s,QByteArray bytes,QString target)const{
    const auto spec=asiaSession(s);
    if(spec.first.isEmpty()||s=="^TWII"||target!=asiaQuoteTarget(s))return {};
    QTimeZone zone(spec.first);
    const auto r=json(bytes).toMap().value("chart").toMap().value("result").toList().value(0).toMap();
    const auto m=r.value("meta").toMap();
    if(m.value("symbol").toString()!=s)return {};
    const QTimeZone reported(m.value("exchangeTimezoneName").toString().toUtf8());
    const auto ts=QDateTime::fromSecsSinceEpoch(m.value("regularMarketTime").toLongLong(),zone);
    if(!reported.isValid()||reported.offsetFromUtc(ts)!=zone.offsetFromUtc(ts)||!ts.isValid()||
        iso(ts.date())!=target||ts>now().addSecs(90))return {};
    // Prefer the existing strict close parser when an actual daily close is available.
    auto closed=yahooAsiaClose(s,bytes,target);
    if(!closed.isEmpty())return closed;
    const auto stamps=r.value("timestamp").toList();
    const auto prices=r.value("indicators").toMap().value("quote").toList().value(0).toMap().value("close").toList();
    if(stamps.size()!=prices.size())return {};
    QDate prevDate;double prev=NaN;
    for(qsizetype i=0;i<stamps.size();++i){
        auto d=QDateTime::fromSecsSinceEpoch(stamps[i].toLongLong(),zone).date();
        double p=num(prices[i]);
        if(d<ts.date()&&d.dayOfWeek()<=5&&positive(p)&&(!prevDate.isValid()||d>prevDate)){prevDate=d;prev=p;}
    }
    double p=num(m.value("regularMarketPrice"));
    if(!positive(p)||!positive(prev)||!prevDate.isValid()||prevDate.daysTo(ts.date())>10)return {};
    return {{"symbol",s},{"price",p},{"previous",prev},{"change",p-prev},{"pct",(p/prev-1)*100},{"date",target},{"prev_date",iso(prevDate)},{"source","Yahoo Finance報價參考"},{"snapshot",true},{"reference",true},{"market_ts",ts.toSecsSinceEpoch()}};
}
QVariantMap Market::stockQAsia(QString s,QStringList row)const{
    auto spec=asiaSession(s);
    if(spec.first.isEmpty()||s=="^TWII"||row.size()!=9)return {};
    QTimeZone zone(spec.first);
    auto local=now().toTimeZone(zone);
    const auto target=asiaQuoteTarget(s);
    const auto d=day(target);
    if(!d.isValid())return {};
    double p=num(row[1]),ch=num(row[2]),pct=num(row[3]),prev=p-ch;
    if(!positive(p)||!positive(prev)||!std::isfinite(ch)||!std::isfinite(pct)||std::abs(ch/prev*100-pct)>0.08)return {};
    QString stamp=clean(row[8]);
    const auto t=QTime::fromString(stamp,"HH:mm");
    QVariantMap out{{"symbol",s},{"price",p},{"previous",prev},{"change",ch},{"pct",ch/prev*100},{"date",target},{"prev_date","來源昨收"},{"source","StockQ報價參考"},{"snapshot",true},{"reference",true}};
    if(t.isValid()){
        // Time-only rows are accepted only within the current local session,
        // close to the current time; never relabel yesterday's close as today.
        if(d!=local.date()||t<QTime(9,0)||t>spec.second.addSecs(30*60))return {};
        auto ts=QDateTime(d,t,zone);
        if(ts>now().addSecs(90)||ts.secsTo(now())>90*60)return {};
        out["market_ts"]=ts.toSecsSinceEpoch();
    }else{
        const auto md=QRegularExpression("^(\\d{1,2})/(\\d{1,2})$").match(stamp);
        if(!md.hasMatch()||md.captured(1).toInt()!=d.month()||md.captured(2).toInt()!=d.day()||
            (d==local.date()&&local.time()<spec.second))return {};
        out["source"]="StockQ收盤參考";
    }
    return out;
}
bool Market::asiaQuoteReady(QString s)const{
    auto q=current.value(s).toMap();
    return !q.isEmpty()&&!q.contains("error")&&q.value("date").toString()==asiaQuoteTarget(s);
}
void Market::parseStockQAsia(QString html){
    const QMap<QString,QString> names{{"澳洲","^AXJO"},{"澳洲股市","^AXJO"},{"日經225","^N225"},{"韓國","^KS11"},{"上海綜合","000001.SS"},{"深證成指","399001.SZ"},{"香港恆生","^HSI"},{"香港恒生","^HSI"},{"香港國企","^HSCE"},{"新加坡","^STI"}};
    const QRegularExpression mobileName(R"(^(.+?)(\d{1,2}[:/]\d{2})$)");
    const QRegularExpression mobileChange(R"(^([+-]?\d[\d,.]*)%([+-]?\d[\d,.]*)$)");
    for(auto row:htmlRows(html)){
        for(auto &cell:row)cell=clean(cell);
        QStringList normalized;
        if(row.size()==9||row.size()==5){
            normalized={row[0],row[1],row[2],row[3],"","","","",row.last()};
        }else if(row.size()==3){
            // Modern mobile layout combines market with local time, and percent with points.
            auto a=mobileName.match(row[0]),c=mobileChange.match(row[2]);
            if(!a.hasMatch()||!c.hasMatch())continue;
            normalized={a.captured(1),row[1],c.captured(2),c.captured(1),"","","","",a.captured(2)};
        }else continue;
        auto s=names.value(normalized[0]);
        if(s.isEmpty()||!kinds.contains(s)||asiaQuoteReady(s))continue;
        auto q=stockQAsia(s,normalized);
        if(!q.isEmpty())merge(s,q);
    }
}
void Market::startStockQBrowser(){
#ifdef Q_OS_ANDROID
    stockQWebPending=true;
    const auto context=QNativeInterface::QAndroidApplication::context();
    if(!context.isValid()){stockQWebPending=false;yahooAsia();return;}
    const int serial=++stockQSerial;
    QJniObject::callStaticMethod<void>("org/fred/premarket/StockQBrowser","start","(Landroid/content/Context;I)V",context.object<jobject>(),jint(serial));
    auto *timer=new QTimer(this);
    auto *clock=new QElapsedTimer;clock->start();
    connect(timer,&QTimer::timeout,this,[this,timer,clock,serial](){
        auto data=QJniObject::callStaticObjectMethod("org/fred/premarket/StockQBrowser","result","(I)Ljava/lang/String;",jint(serial));
        const QString raw=data.isValid()?data.toString():QString{};
        if(raw.isEmpty()&&clock->elapsed()<18000)return;
        timer->stop();timer->deleteLater();delete clock;
        QJniObject::callStaticMethod<void>("org/fred/premarket/StockQBrowser","stop","(I)V",jint(serial));
        const auto rows=json(raw.toUtf8()).toList();
        int n=0;
        const QMap<QString,QString> names{{"澳洲股市","^AXJO"},{"日經225","^N225"},{"韓國","^KS11"},{"上海綜合","000001.SS"},{"深證成指","399001.SZ"},{"香港恆生","^HSI"},{"香港國企","^HSCE"},{"新加坡","^STI"}};
        for(const auto &v:rows){
            const auto a=v.toList();if(a.size()!=5)continue;
            const auto s=names.value(clean(a[0].toString()));
            if(s.isEmpty()||asiaQuoteReady(s))continue;
            QStringList row{a[0].toString(),a[1].toString(),a[2].toString(),a[3].toString(),"","","","",a[4].toString()};
            auto q=stockQAsia(s,row);
            if(q.isEmpty())continue;
            q["source"]=q.value("market_ts").toLongLong()?"StockQ WebView報價":"StockQ WebView收盤參考";
            merge(s,q);++n;
        }
        note("StockQ WebView",QString("取得 %1/8；缺漏轉 Yahoo").arg(n));
        stockQWebPending=false;yahooAsia();pump();
    });
    timer->start(500);
#else
    stockQAsiaPrimary();
#endif
}
void Market::stockQAsiaPrimary(int attempt){
    const QStringList urls{"https://m.stockq.org/asia.php","https://m.stockq.org/asia.php?layout=legacy","https://www.stockq.org/market/asia.php"};
    bool missingStockQ=false;
    for(auto s:QStringList{"^N225","^KS11","^HSI","^HSCE","000001.SS","399001.SZ","^STI","^AXJO"})
        if(!asiaQuoteReady(s))missingStockQ=true;
    if(attempt>=urls.size()||!missingStockQ){yahooAsia();return;}
    enqueue(urls[attempt],[this,attempt](QByteArray b,QString e,int){
        if(e.isEmpty())parseStockQAsia(decode(b));
        else note("StockQ亞股",e);
        stockQAsiaPrimary(attempt+1);
    });
}
void Market::yahooAsia(){
    for(auto s:kinds.keys()){
        auto target=asiaQuoteTarget(s);
        if(target.isEmpty()||s=="^TWII")continue;
        if(asiaQuoteReady(s))continue;
        auto suffix="/v8/finance/chart/"+enc(s)+"?range=15d&interval=1d";
        enqueue("https://query1.finance.yahoo.com"+suffix,[this,s,target,suffix](QByteArray b,QString e,int code){
            auto q=e.isEmpty()?yahooAsiaQuote(s,b,target):QVariantMap{};
            if(!q.isEmpty()){merge(s,q);return;}
            if(code==429){note(s+" Yahoo","限流，保留既有來源");return;}
            enqueue("https://query2.finance.yahoo.com"+suffix,[this,s,target](QByteArray b,QString e,int){
                auto q=e.isEmpty()?yahooAsiaQuote(s,b,target):QVariantMap{};
                if(!q.isEmpty())merge(s,q);else note(s+" Yahoo","亞洲收盤日期待核，可能休市或延遲");
            });
        });
    }
}
void Market::yahooPrimary(bool stocksOnly){
    const QString target=iso(expectedUS(now().toTimeZone(ny())));
    const bool trading=usTrading(now().toTimeZone(ny()));
    if(target.isEmpty())return;
    for(auto s:kinds.keys()){
        if(kinds.value(s)!="close"||(!s.startsWith('^'))!=stocksOnly)continue;
        auto old=current.value(s).toMap();
        if(trading?usQuoteReady(old):old.value("daily_close").toBool()&&old.value("date").toString()==target)continue;
        auto suffix="/v8/finance/chart/"+enc(s)+"?range=10d&interval=1d";
        auto parse=[this,s,target](QByteArray b){
            if(usTrading(now().toTimeZone(ny())))return yahooUSQuote(s,b);
            auto q=yahooIndexClose(s,b,iso(expectedUS(now().toTimeZone(ny()))));
            return q.isEmpty()?yahooUSQuote(s,b):q;
        };
        enqueue("https://query1.finance.yahoo.com"+suffix,[this,s,suffix,parse](QByteArray b,QString e,int code){
            auto q=e.isEmpty()?parse(b):QVariantMap{};
            if(!q.isEmpty()){merge(s,q);return;}
            if(code==429){note(s+" Yahoo","限流，轉原有來源");return;}
            enqueue("https://query2.finance.yahoo.com"+suffix,[this,s,parse](QByteArray b,QString e,int){
                auto q=e.isEmpty()?parse(b):QVariantMap{};
                if(!q.isEmpty())merge(s,q);else note(s+" Yahoo","無本交易時段有效報價，轉原有來源");
            });
        });
    }
}
void Market::retryStaleIndices(){
    const auto target=usQuoteTarget();
    if(usTrading(now().toTimeZone(ny()))||target.isEmpty()||current.contains("DLELY"))return;
    enqueue("https://www.investing.com/equities/delta-electronics-adr-historical-data",[this,target](QByteArray b,QString e,int){
        if(!e.isEmpty()||target!=usQuoteTarget())return;
        auto q=daily("DLELY",historyTable(decode(b),"Price"),"Investing GDR OTC日收盤參考");
        auto prev=day(target).addDays(-1);while(usClosed(prev))prev=prev.addDays(-1);
        if(q.value("date").toString()==target&&q.value("prev_date").toString()==iso(prev)){q["close_unconfirmed"]=true;merge("DLELY",q);}
        else note("DLELY","GDR 無符合日期報價");
    });
}
void Market::refresh(){if(active)return;auditResults.clear();active=true;done=false;stage=0;usBlocked=false;cboeAttempts=0;notes.clear();current.clear();for(auto s:kinds.keys())if(kinds.value(s)=="close")saved.remove(s);message="更新中｜先查美股時效";emit changed();twse();startStockQBrowser();yahooPrimary(false);if(!usTrading(now().toTimeZone(ny()))){investingIndicesNext({"^SOX","^IXIC","^GSPC","^DJI"},usQuoteTarget());stockAnalysisPrimaryStocks();}else note("美股盤中","Yahoo盤中報價待驗證；不顯示昨收");pump();}
void Market::advance(){++stage;if(stage==1){nasdaqIndicesNext({"^SOX","^IXIC"},usQuoteTarget());}else if(stage==2){fred(missing());frank();if(!current.contains("^TWII"))twse();special();}else if(stage==3)cboeNext();else if(stage==4)anueFallback();else if(stage==5)commodityFallback();else if(stage==6)lastChance();else if(stage==7)refreshStaleUS();else if(stage==8)retryStaleIndices();else if(stage==9){indexBackup();usStocks();}else {finish();return;}pump();}
void Market::finish(){int ok=current.size();for(auto s:missing()){QVariantMap q{{"symbol",s},{"error","來源無有效行情"}};current[s]=q;if(!saved.contains(s))saved[s]=q;}active=false;done=true;message=now().toTimeZone(tw()).toString("MM/dd HH:mm")+QString("｜%1/%2｜缺 %3").arg(ok).arg(kinds.size()).arg(kinds.size()-ok);int stale=0;for(auto s:kinds.keys()){auto q=current.value(s).toMap();if(kinds.value(s)=="close"&&(!usQuoteReady(q)||q.value("close_unconfirmed").toBool()||(!usTrading(now().toTimeZone(ny()))&&!q.value("daily_close").toBool())))++stale;}int asiaPending=0;for(auto s:kinds.keys()){auto expected=asiaQuoteTarget(s);auto q=current.value(s).toMap();if(!expected.isEmpty()&&(q.contains("error")||q.value("date").toString()<expected))++asiaPending;}message+=QString("｜美股待核 %1｜亞股待核 %2").arg(stale).arg(asiaPending);QMap<QString,int> count;for(auto v:current){auto q=v.toMap();if(!q.contains("error"))++count[q.value("source").toString()];}QStringList summary;for(auto i=count.begin();i!=count.end();++i)summary<<i.key()+QString::number(i.value());QStringList absent;for(auto s:current.keys())if(current.value(s).toMap().contains("error"))absent<<s;notes.prepend(message+"\n"+summary.join("｜")+"\n缺漏代號："+absent.join("、"));emit changed();}
QVariantMap Market::core()const{
    auto weights=cfg.value("CORE").toMap();const QString date=usQuoteTarget();
    int w=0,n=0;double score=0;QStringList present;bool provisional=false;
    if((active||done)&&!date.isEmpty())for(auto s:weights.keys()){
        auto q=current.value(s).toMap();
        if(usQuoteReady(q)){
            provisional=provisional||q.value("close_unconfirmed").toBool();int wt=weights[s].toInt();w+=wt;++n;score+=wt*q.value("pct").toDouble();present<<s;
        }
    }
    bool valid=w>=80&&present.contains("TSM")&&present.contains("^SOX")&&present.contains("^IXIC");
    double v=w?score/w:0;
    return {{"date",date},{"trading",usTrading(now().toTimeZone(ny()))},{"provisional",provisional},{"weight",w},{"count",n},{"valid",valid},{"score",v},{"direction",valid?(v>=.35?"偏多":v<=-.35?"偏空":"多空分歧／中性"):"核心日期／資料待確認"}};
}
QString Market::format(double v,int decimals,bool sign)const{QString t=QLocale(QLocale::English,QLocale::UnitedStates).toString(v,'f',decimals);return sign&&v>=0?"+"+t:t;}
QString Market::stamp(QVariantMap q)const{auto ts=q.value("market_ts").toLongLong();return ts?QDateTime::fromSecsSinceEpoch(ts,tw()).toString("MM/dd HH:mm"):q.value("date").toString();}
bool Market::selfTest(){fixedNow=QDateTime(QDate(2026,11,26),QTime(2,0),Qt::UTC);bool ok=kinds.size()==72&&!kinds.contains("^KQ11")&&kinds.contains("^KS11")&&kinds.value("DLELY")=="close"&&kinds.value("AUOTY")=="close"&&kinds.value("CHT")=="close"&&pages().size()==15&&groups().size()==8;auto q=daily("^SOX",csvPairs("observation_date,NASDAQSOX\n2026-11-24,8800\n2026-11-25,9000\n2026-11-26,.\n","NASDAQSOX"),"FRED");ok=ok&&q.value("date")=="2026-11-25"&&q.value("price").toDouble()==9000;auto html=[](QStringList cells){return "<tr><td>"+cells.join("</td><td>")+"</td></tr>";};QString br=html({"11/25","近月倫敦布蘭特原油","ICE","美元/桶","91.40","2.03","2.27"});ok=ok&&commodity("BRENT",br).value("price").toDouble()==91.4&&commodity("BRENT",QString(br).replace("ICE","NYMEX")).isEmpty();QString us="<h1>US-NVDA NVIDIA</h1>"+html({"日期","收盤價","漲跌","漲%","開盤價","最高價","最低價","昨收"})+html({"2026/11/25","101","1","1","100","102","99","100"});ok=ok&&anueUS("NVDA",us).value("price").toDouble()==101&&anueUS("AMD",us).isEmpty();auto twq=snapshot("^TWII",25000,24900,QDateTime(QDate(2026,11,26),QTime(9,20),tw()),"TWSE");ok=ok&&twq.value("price").toDouble()==25000;QString ix=QString(us).replace("US-NVDA NVIDIA","US-SOX");ok=ok&&anueUS("^SOX",ix).value("price").toDouble()==101&&anueUS("^IXIC",ix).isEmpty();auto hist=html({"Date","Open","High","Low","Close","Adj. Close","Change","Volume"})+html({"Nov 25, 2026","90","110","80","101","99","1%","123"})+html({"Nov 24, 2026","90","110","80","100","98","1%","123"});auto histq=daily("DELL",historyTable(hist,"Close"),"StockAnalysis");ok=ok&&histq.value("price").toDouble()==101&&histq.value("previous").toDouble()==100;// Reproduce the Dec 8 Taipei before/after close boundary.
    fixedNow=QDateTime(QDate(2026,12,7),QTime(20,52),Qt::UTC);
    ok=ok&&expectedUS(now().toTimeZone(ny()))==QDate(2026,12,4);
    fixedNow=QDateTime(QDate(2026,12,7),QTime(21,11),Qt::UTC);
    ok=ok&&expectedUS(now().toTimeZone(ny()))==QDate(2026,12,7);
    done=true;
    for(auto s:cfg.value("CORE").toMap().keys())current[s]=QVariantMap{{"date","2026-12-04"},{"daily_close",true},{"pct",-5.0}};
    ok=ok&&!core().value("valid").toBool()&&core().value("weight").toInt()==0;
    for(auto s:cfg.value("CORE").toMap().keys()){auto q=current.value(s).toMap();q["date"]="2026-12-07";current[s]=q;}
    ok=ok&&core().value("valid").toBool()&&core().value("weight").toInt()==100;
    ok=ok&&expectedUS(QDateTime(QDate(2026,12,25),QTime(16,0),ny()))==QDate(2026,12,24);
    ok=ok&&expectedUS(QDateTime(QDate(2026,11,27),QTime(13,0),ny()))==QDate(2026,11,27);
    fixedNow=QDateTime(QDate(2026,12,7),QTime(21,40),Qt::UTC);
    auto fixture=QString(R"({"chart":{"result":[{"meta":{"symbol":"^SOX","exchangeTimezoneName":"America/New_York","regularMarketTime":%1},"timestamp":[%2,%3],"indicators":{"quote":[{"close":[9362.48,8964.53]}]}}]}})")
        .arg(QDateTime(QDate(2026,12,7),QTime(16,0),ny()).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,4),QTime(9,30),ny()).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,7),QTime(9,30),ny()).toSecsSinceEpoch());
    auto yq=yahooIndexClose("^SOX",fixture.toUtf8(),"2026-12-07");
    ok=ok&&yq.value("date")=="2026-12-07"&&yq.value("price").toDouble()==8964.53&&yahooIndexClose("^IXIC",fixture.toUtf8(),"2026-12-07").isEmpty();
    auto sq=yahooIndexClose("TSM",QString(fixture).replace("^SOX","TSM").toUtf8(),"2026-12-07");
    auto sp=yahooIndexClose("^GSPC",QString(fixture).replace("^SOX","^GSPC").toUtf8(),"2026-12-07");
    ok=ok&&!sq.isEmpty()&&!sp.isEmpty()&&yahooIndexClose("TWD=X",QString(fixture).replace("^SOX","TWD=X").toUtf8(),"2026-12-07").isEmpty();
    fixedNow=QDateTime(QDate(2026,12,7),QTime(22,2),Qt::UTC);
    ok=ok&&asiaExpected("^N225")=="2026-12-07"&&asiaExpected("^KS11")=="2026-12-07"&&asiaExpected("^AXJO")=="2026-12-07";
    QTimeZone jp("Asia/Tokyo");
    auto asiaFixture=QString(R"({"chart":{"result":[{"meta":{"symbol":"^N225","exchangeTimezoneName":"Asia/Tokyo","regularMarketTime":%1},"timestamp":[%2,%3],"indicators":{"quote":[{"close":[100,101]}]}}]}})")
        .arg(QDateTime(QDate(2026,12,7),QTime(15,30),jp).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,4),QTime(9,0),jp).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,7),QTime(9,0),jp).toSecsSinceEpoch());
    ok=ok&&yahooAsiaClose("^N225",asiaFixture.toUtf8(),"2026-12-07").value("date")=="2026-12-07"&&yahooAsiaClose("^KS11",asiaFixture.toUtf8(),"2026-12-07").isEmpty();
    fixedNow=QDateTime(QDate(2026,12,7),QTime(22,2),Qt::UTC);
    auto otcFixture=QString(fixture).replace("^SOX","AUOTY").replace(
        QString::number(QDateTime(QDate(2026,12,7),QTime(16,0),ny()).toSecsSinceEpoch()),
        QString::number(QDateTime(QDate(2026,12,7),QTime(15,42),ny()).toSecsSinceEpoch()));
    ok=ok&&yahooIndexClose("AUOTY",otcFixture.toUtf8(),"2026-12-07").value("date")=="2026-12-07";
    ok=ok&&yahooIndexClose("CHT",QString(fixture).replace("^SOX","CHT").toUtf8(),"2026-12-07").value("date")=="2026-12-07";
    fixedNow=QDateTime(QDate(2026,12,7),QTime(21,5),Qt::UTC);
    ok=ok&&yahooIndexClose("AUOTY",otcFixture.toUtf8(),"2026-12-07").isEmpty();
    fixedNow=QDateTime(QDate(2026,12,8),QTime(0,41),Qt::UTC);
    auto drFixture=QString("<title>Taiwan Semiconductor (TSM) Stock Price History</title>")+html({"Date","Open","High","Low","Close","Adj. Close","Change","Volume"})+
        html({"Dec 7, 2026","340","350","330","340.8","340.8","-4.91%","123"})+
        html({"Dec 4, 2026","350","360","340","358.41","358.41","1%","123"});
    ok=ok&&isTaiwanDR("TSM")&&isTaiwanDR("DLELY")&&!isTaiwanDR("HIMX")&&!isTaiwanDR("NVDA");
    ok=ok&&stockAnalysisClose("TSM",drFixture,"2026-12-07").value("price").toDouble()==340.8;
    ok=ok&&stockAnalysisClose("UMC",drFixture,"2026-12-07").isEmpty()&&stockAnalysisClose("TSM",drFixture,"2026-12-04").isEmpty();
    ok=ok&&stockAnalysisClose("NVDA",QString(drFixture).replace("(TSM)","(NVDA)"),"2026-12-07").value("price").toDouble()==340.8&&stockAnalysisClose("^SOX",drFixture,"2026-12-07").isEmpty();
    fixedNow=QDateTime(QDate(2026,12,7),QTime(23,50),Qt::UTC);
    auto oldAsia=QVariantMap{{"symbol","^N225"},{"price",101.0},{"previous",100.0},{"change",1.0},{"pct",1.0},{"date","2026-12-07"},{"prev_date","2026-12-04"},{"source","測試日收盤"}};
    ok=ok&&structural("^N225",oldAsia)=="內部檢查通過";
    fixedNow=QDateTime(QDate(2026,12,8),QTime(0,41),Qt::UTC);
    ok=ok&&structural("^N225",oldAsia)!="內部檢查通過";
    oldAsia["date"]="2026-12-04";oldAsia["prev_date"]="2026-12-03";
    ok=ok&&structural("^N225",oldAsia)!="內部檢查通過";
    fixedNow=QDateTime(QDate(2026,12,8),QTime(6,43),Qt::UTC);
    ok=ok&&asiaQuoteTarget("^N225")=="2026-12-08"&&asiaQuoteTarget("^HSI")=="2026-12-08"&&asiaExpected("^HSI")=="2026-12-07";
    auto jpNow=QDateTime(QDate(2026,12,8),QTime(15,20),jp).toSecsSinceEpoch();
    auto live=QString(R"({"chart":{"result":[{"meta":{"symbol":"^N225","exchangeTimezoneName":"Asia/Tokyo","regularMarketTime":%1,"regularMarketPrice":102},"timestamp":[%2,%3],"indicators":{"quote":[{"close":[101,102]}]}}]}})")
        .arg(jpNow).arg(QDateTime(QDate(2026,12,7),QTime(9,0),jp).toSecsSinceEpoch()).arg(QDateTime(QDate(2026,12,8),QTime(9,0),jp).toSecsSinceEpoch());
    auto liveq=yahooAsiaQuote("^N225",live.toUtf8(),"2026-12-08");
    ok=ok&&liveq.value("price").toDouble()==102&&liveq.value("snapshot").toBool()&&!liveq.value("daily_close").toBool();
    ok=ok&&yahooAsiaQuote("^N225",asiaFixture.toUtf8(),"2026-12-08").isEmpty();
    QStringList sqrow{"香港恆生","22500","100","0.45%","22600","22400","22450","0%","14:35"};
    ok=ok&&stockQAsia("^HSI",sqrow).value("date")=="2026-12-08";
    sqrow[8]="12/07";ok=ok&&stockQAsia("^HSI",sqrow).isEmpty();
    current.clear();saved.clear();
    parseStockQAsia(html({"香港恆生 14:35","22,500","+0.45% +100"}));
    ok=ok&&asiaQuoteReady("^HSI")&&current.value("^HSI").toMap().value("price").toDouble()==22500;
    parseStockQAsia(html({"上海綜合","3600","-18","-0.50%","14:33"}));
    ok=ok&&asiaQuoteReady("000001.SS")&&current.value("000001.SS").toMap().value("price").toDouble()==3600;
    parseStockQAsia(html({"香港國企 14:35","","%"}));
    ok=ok&&!asiaQuoteReady("^HSCE");
    parseStockQAsia(html({"香港恆生 14:36","22,600","+0.90% +200"}));
    ok=ok&&current.value("^HSI").toMap().value("price").toDouble()==22500;
    saved.clear();current.clear();
    // Taipei 12/09 04:43 = New York 12/08 15:43: the current session wins.
    fixedNow=QDateTime(QDate(2026,12,8),QTime(20,43),Qt::UTC);
    auto usLive=QString(R"({"chart":{"result":[{"meta":{"symbol":"^SOX","exchangeTimezoneName":"America/New_York","regularMarketTime":%1,"regularMarketPrice":8949.34},"timestamp":[%2,%3],"indicators":{"quote":[{"close":[8991.85,8949.34]}]}}]}})")
        .arg(now().addSecs(-60).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,7),QTime(9,30),ny()).toSecsSinceEpoch())
        .arg(QDateTime(QDate(2026,12,8),QTime(9,30),ny()).toSecsSinceEpoch());
    auto usq=yahooUSQuote("^SOX",usLive.toUtf8());
    ok=ok&&usQuoteTarget()=="2026-12-08"&&usQuoteReady(usq)&&usq.value("price").toDouble()==8949.34&&usq.value("previous").toDouble()==8991.85&&!usq.value("daily_close").toBool();
    ok=ok&&yahooUSQuote("^IXIC",usLive.toUtf8()).isEmpty()&&yahooUSQuote("^SOX",fixture.toUtf8()).isEmpty();
    merge("^SOX",usq);auto older=usq;older["market_ts"]=usq.value("market_ts").toLongLong()-60;older["price"]=1.0;merge("^SOX",older);
    ok=ok&&current.value("^SOX").toMap().value("price").toDouble()==8949.34;
    auto previous=usq;previous["date"]="2026-12-07";previous["daily_close"]=true;merge("^SOX",previous);
    ok=ok&&current.value("^SOX").toMap().value("date")=="2026-12-08"&&!usQuoteReady(previous);
    for(auto sym:cfg.value("CORE").toMap().keys())current[sym]=usq;
    ok=ok&&core().value("valid").toBool()&&core().value("weight").toInt()==100;
    auto staleUS=usq;staleUS["market_ts"]=now().addSecs(-21*60).toSecsSinceEpoch();
    for(auto sym:cfg.value("CORE").toMap().keys())current[sym]=staleUS;
    ok=ok&&!usQuoteReady(staleUS)&&!core().value("valid").toBool();
    fixedNow=fixedNow.addSecs(21*60);
    ok=ok&&usQuoteTarget()=="2026-12-08"&&usQuoteReady(usq)&&!usQuoteReady(staleUS);
    auto official=usq;official["daily_close"]=true;official.remove("snapshot");official.remove("market_ts");
    merge("^SOX",official);
    ok=ok&&current.value("^SOX").toMap().value("daily_close").toBool();
    current.clear();saved.clear();
    // R6 screenshot regression fixture, not a live-network test.
    fixedNow=QDateTime(QDate(2026,12,8),QTime(21,38),Qt::UTC);
    QString inv="<title>PHLX Semiconductor Historical Data</title>"+html({"Date","Price","Open"})+
        html({"Dec 8, 2026","8933.80","9000"})+html({"Dec 7, 2026","8991.80","9000"});
    auto iq=investingIndexClose("^SOX",inv,"2026-12-08");
    ok=ok&&!iq.isEmpty()&&iq.value("price").toDouble()==8933.8&&iq.value("close_unconfirmed").toBool();
    ok=ok&&investingIndexClose("^SOX",QString(inv).replace("Dec 8, 2026","Dec 4, 2026"),"2026-12-08").isEmpty();
    ok=ok&&investingIndexClose("^DJI",inv,"2026-12-08").isEmpty();
    merge("TSM",previous);ok=ok&&!current.contains("TSM");
    merge("^SOX",iq);ok=ok&&current.value("^SOX").toMap().value("date")=="2026-12-08";
    auto nq=nasdaqOverview("^SOX","<div>PHLX Semiconductor SOX DATA AS OF 12/08/2026</div><p>8,933.82 -59.01 -0.65%</p><p>Previous Close 8,991.85</p>","2026-12-08");
    ok=ok&&!nq.isEmpty()&&!nq.value("consistent").toBool();
    fixedNow=QDateTime(QDate(2026,12,9),QTime(15,0),Qt::UTC);
    ok=ok&&investingIndexClose("^SOX",inv,usQuoteTarget()).isEmpty()&&!usQuoteReady(iq);
    current.clear();saved.clear();done=false;fixedNow={};qInfo()<< (ok?"PASS R20.14 native parser and session tests":"FAIL R20.14 native parser and session tests");return ok;}
