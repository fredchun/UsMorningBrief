#include "memorydb.h"
#include "brief.h"
#include <QGuiApplication>
#include <QUrlQuery>
#include <algorithm>
#include <QTimeZone>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif
namespace {
bool exec(QSqlDatabase&db,const QString&sql,const QVariantList&vals={}){
 QSqlQuery q(db);if(!q.prepare(sql))return false;for(auto v:vals)q.addBindValue(v);return q.exec();
}
QString cacheUrl(QString raw){
 QUrl u(raw);if(!u.isValid()||u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty())return {};
 u.setFragment(QString());QUrlQuery query(u),clean;
 for(auto item:query.queryItems(QUrl::FullyEncoded)){
  auto k=item.first.toLower();
  if(k.startsWith("utm_")||k=="gclid"||k=="fbclid"||k=="guccounter"||k=="guce_referrer"||k=="guce_referrer_sig")continue;
  clean.addQueryItem(item.first,item.second);
 }
 if(u.host()=="news.google.com"&&(u.path().startsWith("/rss/articles/")||u.path().startsWith("/articles/")||u.path().startsWith("/read/"))){
  const auto id=u.path().split('/',Qt::SkipEmptyParts).last();u.setPath("/articles/"+id);u.setQuery(QString());
 }else if(clean.isEmpty())u.setQuery(QString());else u.setQuery(clean);
 if(u.path().isEmpty())u.setPath("/");
 return u.toString(QUrl::FullyEncoded);
}
bool completeAnalysis(const QVariantMap&a){
 const auto p=a.value("paragraphs").toList();if(p.isEmpty())return false;
 for(const auto&v:p){auto m=v.toMap();if(m.value("en").toString().trimmed().isEmpty()||m.value("zh").toString().trimmed().isEmpty())return false;}
 return a.value("aiComplete").toBool()||!a.value("summary").toString().trimmed().isEmpty()||!a.value("headlineZh").toString().trimmed().isEmpty();
}
QString bodyHash(const QVariantList&p){QStringList en;for(auto v:p)en<<v.toMap().value("en").toString();return QString::fromLatin1(QCryptographicHash::hash(en.join("\n\n").toUtf8(),QCryptographicHash::Sha256).toHex());}
bool sameTitle(const QString&a,const QString&b){return a.simplified().compare(b.simplified(),Qt::CaseInsensitive)==0;}
bool cacheTable(QSqlDatabase&d){return exec(d,"CREATE TABLE IF NOT EXISTS morningbrief_analysis_cache (url TEXT NOT NULL, title TEXT NOT NULL, article_id INTEGER NOT NULL, content_hash TEXT NOT NULL, snapshot_json TEXT NOT NULL, PRIMARY KEY(url,title), FOREIGN KEY(article_id) REFERENCES articles(id) ON DELETE CASCADE)");}
bool aiTable(QSqlDatabase& db){return exec(db,"CREATE TABLE IF NOT EXISTS morningbrief_ai_settings (id INTEGER PRIMARY KEY CHECK(id=1), api_key TEXT NOT NULL, model TEXT NOT NULL)");}
bool writeAi(QSqlDatabase& db,const QString& key,const QString& model){
 return !key.trimmed().isEmpty()&&exec(db,"INSERT INTO morningbrief_ai_settings(id,api_key,model) VALUES(1,?,?) ON CONFLICT(id) DO UPDATE SET api_key=excluded.api_key,model=excluded.model",{key,model});
}
QVariantMap readAi(const QSqlDatabase& db){
 QSqlQuery q(db);if(!q.exec("SELECT api_key,model FROM morningbrief_ai_settings WHERE id=1")||!q.next())return {};
 return {{"key",q.value(0)},{"model",q.value(1)}};
}
QSet<QString> cols(QSqlDatabase&db,QString table){QSqlQuery q(db);QSet<QString> a;if(q.exec("PRAGMA table_info("+table+")"))while(q.next())a.insert(q.value(1).toString());return a;}
bool has(QSqlDatabase&db,QString table,QStringList names){auto a=cols(db,table);for(auto n:names)if(!a.contains(n))return false;return true;}
#ifdef Q_OS_ANDROID
const char* storageClass="org/fred/morningbrief/SharedMemory";
QJniObject context(){return QNativeInterface::QAndroidApplication::context();}
#endif
}
MemoryDb::MemoryDb(Brief*b,QObject*p):QObject(p),brief(b){
#ifdef Q_OS_ANDROID
 auto c=context();path=QJniObject::callStaticObjectMethod(storageClass,"path","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();
#else
 path=QDir::homePath()+"/DaFuGui/Data/finance_english_memory.sqlite";
#endif
 pendingPath=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/pending-vocab-save.json";
 {QFile file(pendingPath);if(file.open(QIODevice::ReadOnly)){auto doc=QJsonDocument::fromJson(file.readAll());if(doc.isArray()){pendingAutosaves=doc.toVariant().toList();for(auto &v:pendingAutosaves){auto entry=v.toMap();if(!entry.contains("savedAt"))entry["savedAt"]=QFileInfo(file).lastModified().toUTC().toString(Qt::ISODate);v=entry;}}}}
 if(!pendingAutosaves.isEmpty())autoMsg=QString("待自動補存 %1 篇").arg(pendingAutosaves.size());
 db=QSqlDatabase::addDatabase("QSQLITE","morning_shared");
 db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
 // Open the existing fixed path at startup; manually reload after placing a file.
#ifdef Q_OS_ANDROID
 connect(qGuiApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state){
  if(state!=Qt::ApplicationActive)return;
  auto c=context();
  const QString error=QJniObject::callStaticObjectMethod(storageClass,"takeStatus","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();
  if(!error.isEmpty()){fail(error);return;}
  if(!permission()&&valid){db.close();valid=false;saved.clear();dbWords.clear();updateCombined();}
  if(permission()){
   if(!ensureFolder(path)){fail("無法建立 Documents/DaFuGui 資料夾");return;}
   if(!valid){refresh();return;}
  }else if(!valid)msg="SQLite 尚無儲存權限";
  emit changed();
 });
#endif
 refresh();
}
MemoryDb::~MemoryDb(){db.close();db=QSqlDatabase();QSqlDatabase::removeDatabase("morning_shared");}
bool MemoryDb::permission()const{
#ifdef Q_OS_ANDROID
 auto c=context();return QJniObject::callStaticMethod<jboolean>(storageClass,"allowed","(Landroid/content/Context;)Z",c.object<jobject>());
#else
 return true;
#endif
}
void MemoryDb::grant(){
#ifdef Q_OS_ANDROID
 auto c=context();QJniObject::callStaticMethod<void>(storageClass,"grant","(Landroid/content/Context;)V",c.object<jobject>());
#endif
}
void MemoryDb::reload(){
 if(db.isOpen())db.close();valid=false;saved.clear();dbWords.clear();
 refresh();
}
bool MemoryDb::fail(QString s){msg=s;emit changed();return false;}
bool MemoryDb::compatible(QSqlDatabase&d){
 return has(d,"articles",{"id","title","url","en","zh","source","created_at"})&&has(d,"vocab",{"id","word","kk","pos","zh","example","source_title","created_at"})&&has(d,"article_vocab",{"article_title","word","kk","pos","zh","example"});
}
// SQLite produces a consistent standalone snapshot, including committed WAL pages.
bool MemoryDb::migrateDatabase(const QString& source,const QString& dest){
 if(source.isEmpty()||dest.isEmpty()||source==dest||!QFileInfo(source).isFile()||QFile::exists(dest))return false;
 if(!QDir().mkpath(QFileInfo(dest).absolutePath()))return false;
 QTemporaryDir temp(QFileInfo(dest).absolutePath()+"/.morning-migrate-XXXXXX");
 if(!temp.isValid())return false;
 const QString snapshot=temp.filePath("memory.sqlite");
 bool ok=false;
 {
  auto old=QSqlDatabase::addDatabase("QSQLITE","morning_legacy_copy");
  old.setDatabaseName(source);old.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=3000");
  if(old.open()&&compatible(old)){
   QSqlQuery q(old);
   ok=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";q.finish();
   if(ok)ok=exec(old,"VACUUM INTO ?",{snapshot});
  }
  old.close();
 }
 QSqlDatabase::removeDatabase("morning_legacy_copy");
 if(!ok)return false;
 {
  auto check=QSqlDatabase::addDatabase("QSQLITE","morning_legacy_verify");
  check.setDatabaseName(snapshot);check.setConnectOptions("QSQLITE_OPEN_READONLY");
  ok=check.open()&&compatible(check);
  if(ok){QSqlQuery q(check);ok=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";}
  check.close();
 }
 QSqlDatabase::removeDatabase("morning_legacy_verify");
 // No overwrite or deletion of either user's existing database.
 return ok&&!QFile::exists(dest)&&QFile::rename(snapshot,dest);
}
bool MemoryDb::schema(QSqlDatabase&d){
 if(!d.transaction())return false;
 auto add=[&](QString table,QString col,QString type){return cols(d,table).contains(col)||exec(d,"ALTER TABLE "+table+" ADD COLUMN "+col+" "+type);};
 bool ok=add("vocab","example_zh","TEXT DEFAULT ''")&&add("vocab","word_form","TEXT DEFAULT ''")&&add("vocab","updated_at","TEXT DEFAULT ''")
 &&exec(d,"CREATE TABLE IF NOT EXISTS article_segments(id INTEGER PRIMARY KEY AUTOINCREMENT,article_id INTEGER NOT NULL,segment_index INTEGER NOT NULL,english_text TEXT NOT NULL,chinese_text TEXT DEFAULT '',FOREIGN KEY(article_id) REFERENCES articles(id) ON DELETE CASCADE,UNIQUE(article_id,segment_index))")
 &&exec(d,"CREATE TABLE IF NOT EXISTS analyses(id INTEGER PRIMARY KEY AUTOINCREMENT,article_id INTEGER NOT NULL,content_hash TEXT NOT NULL,model TEXT NOT NULL,result_json TEXT NOT NULL,created_at TEXT NOT NULL,FOREIGN KEY(article_id) REFERENCES articles(id) ON DELETE CASCADE)");
 ok=ok&&aiTable(d)&&cacheTable(d);
 if(!ok||!d.commit()){d.rollback();return false;}return true;
}
QVariantMap MemoryDb::aiSettings()const{return valid&&permission()?readAi(db):QVariantMap{};}
bool MemoryDb::saveAiSettings(const QString& key,const QString& model){return valid&&permission()&&writeAi(db,key,model);}
bool MemoryDb::ensureFolder(const QString& databasePath){
 if(databasePath.isEmpty()||!QDir::isAbsolutePath(databasePath))return false;
 const QString folder=QFileInfo(databasePath).absolutePath();
 return QDir().mkpath(folder)&&QFileInfo(folder).isDir();
}
bool MemoryDb::initializeDatabase(const QString& destination){
 if(QFile::exists(destination)||!ensureFolder(destination))return false;
 QTemporaryDir temp(QFileInfo(destination).absolutePath()+"/.morning-init-XXXXXX");
 if(!temp.isValid())return false;
 const QString snapshot=temp.filePath("memory.sqlite");bool ok=false;
 {
  auto fresh=QSqlDatabase::addDatabase("QSQLITE","morning_initialize");
  fresh.setDatabaseName(snapshot);
  ok=fresh.open()&&exec(fresh,"CREATE TABLE articles(id INTEGER PRIMARY KEY,title TEXT,url TEXT,en TEXT,zh TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP,source TEXT)")
    &&exec(fresh,"CREATE TABLE vocab(id INTEGER PRIMARY KEY,word TEXT COLLATE NOCASE UNIQUE,kk TEXT,pos TEXT,zh TEXT,example TEXT,source_title TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP)")
    &&exec(fresh,"CREATE TABLE article_vocab(article_title TEXT,word TEXT COLLATE NOCASE,kk TEXT,pos TEXT,zh TEXT,example TEXT,PRIMARY KEY(article_title,word))")
    &&compatible(fresh)&&schema(fresh);
  if(ok){QSqlQuery q(fresh);ok=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";}
  fresh.close();
 }
 QSqlDatabase::removeDatabase("morning_initialize");
 // Same-filesystem rename refuses an existing destination. Pending journal is not
 // touched until normal open, integrity verification, and successful SQL commit.
 return ok&&!QFile::exists(destination)&&QFile::rename(snapshot,destination);
}
bool MemoryDb::openExisting(){
 if(db.isOpen())db.close();valid=false;
 if(!permission())return fail("SQLite 尚無儲存權限｜請按儲存權限");
 if(!ensureFolder(path))return fail("無法建立資料夾："+QFileInfo(path).absolutePath());
 if(!QFileInfo(path).isFile()){
  if(QFile::exists(path))return fail("SQLite 路徑已被其他檔案或目錄占用，未修改");
#ifdef Q_OS_ANDROID
  const QDir docs(QFileInfo(path).absolutePath()+"/..");
  const QDir storage(docs.absolutePath()+"/..");
  const QString name=QFileInfo(path).fileName();
  const QStringList legacy={storage.filePath("DaFuGui/Data/"+name),storage.filePath("DarFuGui/Data/"+name),docs.filePath("DarFuGui/Data/"+name),docs.filePath("DaFuGui/Data/"+name),docs.filePath(name),storage.filePath("DaFuGui/"+name),storage.filePath("DarFuGui/"+name)};
  for(const auto&old:legacy)if(QFileInfo(old).isFile()){
   // Same prior user database, relocate by consistent SQLite snapshot, never
   // overwrite or delete the original. If verification fails, do not start empty.
   if(!migrateDatabase(old,path))return fail("找到舊 SQLite，但移轉失敗；原檔保留："+QDir::cleanPath(old));
   break;
  }
#endif
  if(!QFile::exists(path)&&!initializeDatabase(path))return fail("SQLite 建立失敗："+path);
 }
 {QFile file(path);if(!file.open(QIODevice::ReadOnly)||file.read(16)!=QByteArray("SQLite format 3\0",16))return fail("同名檔案不是 SQLite，未修改");}
 db.setDatabaseName(path);if(!db.open())return fail("資料庫無法開啟；請檢查權限");
 bool ok=compatible(db);
 if(ok){QSqlQuery q(db);ok=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";}
 if(!ok||!exec(db,"PRAGMA foreign_keys=ON")||!schema(db)){db.close();return fail("資料庫不相容或無法安全寫入，原資料保留");}
 valid=true;return true;
}
void MemoryDb::refresh(){if(!valid&&!openExisting()){updateCombined();return;}flushAutosaves();updateLists();}
bool MemoryDb::persistPending(){
 if(pendingAutosaves.isEmpty())return !QFile::exists(pendingPath)||QFile::remove(pendingPath);
 if(!QDir().mkpath(QFileInfo(pendingPath).absolutePath()))return false;
 QSaveFile file(pendingPath);if(!file.open(QIODevice::WriteOnly))return false;
 auto bytes=QJsonDocument::fromVariant(pendingAutosaves).toJson(QJsonDocument::Compact);
 if(file.write(bytes)!=bytes.size())return false;return file.commit();
}
bool MemoryDb::enqueueArticle(QVariantMap article,QVariantList words){
 if(article.value("title").toString().trimmed().isEmpty()||article.value("paragraphs").toList().isEmpty())return false;
 const QString hash=bodyHash(article.value("paragraphs").toList()),key=cacheUrl(article.value("url").toString());
 for(qsizetype i=pendingAutosaves.size();i>0;--i){
  auto old=pendingAutosaves.at(i-1).toMap();auto a=old.value("article").toMap();
  if(cacheUrl(a.value("url").toString())==key&&sameTitle(a.value("title").toString(),article.value("title").toString())&&bodyHash(a.value("paragraphs").toList())==hash){
   if(completeAnalysis(a)&&!completeAnalysis(article))return persistPending();
   if(words.isEmpty())words=old.value("words").toList();
   pendingAutosaves.removeAt(i-1);
  }
 }
 pendingAutosaves<<QVariantMap{{"article",article},{"words",words},{"savedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
 return persistPending();
}
void MemoryDb::autoSave(QVariantMap article,QVariantList words){
 if(!completeAnalysis(article)){autoMsg="精讀結果不完整，未存";emit changed();return;}
 article["aiComplete"]=true;
 bool journalOk=enqueueArticle(article,words);
 if(!valid){autoMsg=journalOk?"文章與單字已暫存｜待補存":"暫存失敗｜請勿關閉";updateCombined();return;}
 flushAutosaves();updateLists();
}
void MemoryDb::updateCombined(){
 QVariantList rows=valid?saved:QVariantList{},pendingWords;QSet<QString> seenWords;
 for(qsizetype i=pendingAutosaves.size();i>0;--i){
  auto entry=pendingAutosaves.at(i-1).toMap();auto a=entry.value("article").toMap();
  if(a.value("title").toString().isEmpty()||a.value("paragraphs").toList().isEmpty())continue;
  auto key=cacheUrl(a.value("url").toString()),hash=bodyHash(a.value("paragraphs").toList());
  bool duplicate=false;
  for(qsizetype j=rows.size();j>0;--j){auto r=rows.at(j-1).toMap();if(r.value("urlKey").toString()==key&&r.value("hash").toString()==hash&&sameTitle(r.value("title").toString(),a.value("title").toString())){if(r.value("pending").toBool()){duplicate=true;break;}rows.removeAt(j-1);}}
  if(!duplicate)rows<<QVariantMap{{"id",-i},{"title",a.value("title")},{"source",a.value("source")},{"created_at",entry.value("savedAt")},{"pending",true},{"urlKey",key},{"hash",hash}};
  for(auto item:entry.value("words").toList()){auto word=item.toMap();auto name=word.value("word").toString().trimmed().toCaseFolded();if(name.isEmpty()||seenWords.contains(name))continue;seenWords.insert(name);pendingWords<<word;}
 }
 auto stamp=[](QVariant v){auto s=v.toMap().value("created_at").toString();auto t=QDateTime::fromString(s,Qt::ISODate);if(!t.isValid())t=QDateTime::fromString(s,"yyyy-MM-dd HH:mm:ss");if(t.isValid()&&t.timeSpec()==Qt::LocalTime)t.setTimeZone(QTimeZone::utc());return t.isValid()?t.toMSecsSinceEpoch():qint64(0);};
 std::stable_sort(rows.begin(),rows.end(),[&](const QVariant&a,const QVariant&b){return stamp(a)>stamp(b);});
 combinedArticles=rows;brief->setDbWords(dbWords,pendingWords,valid);emit changed();
}
void MemoryDb::flushAutosaves(){
 if(!valid||pendingAutosaves.isEmpty())return;
 qsizetype total=0,articles=0;
 while(!pendingAutosaves.isEmpty()){
  auto entry=pendingAutosaves.first().toMap();auto words=entry.value("words").toList();
  if(!store(db,entry.value("article").toMap(),words)){
   bool ok=persistPending();
   autoMsg=ok?"自動存檔失敗｜待補存，請按重試":"自動存檔失敗｜暫留本次執行，請勿關閉";
   emit changed();return;
  }
  total+=words.size();++articles;pendingAutosaves.removeFirst();
 }
 bool cleared=persistPending();
 autoMsg=QString("已存 %1 篇・%2 字").arg(articles).arg(total);
 if(!cleared)autoMsg+="｜待存紀錄尚未清除";
 emit changed();
}
void MemoryDb::updateLists(){
 QVariantList words,a;QSqlQuery q(db);
 if(!q.exec("SELECT word,kk,pos,zh,example,example_zh,source_title FROM vocab ORDER BY created_at DESC,id DESC")){fail("單字讀取失敗");return;}
 while(q.next())words<<QVariantMap{{"word",q.value(0)},{"kk",q.value(1)},{"pos",q.value(2)},{"zh",q.value(3)},{"example_en",q.value(4)},{"example_zh",q.value(5)},{"source_title",q.value(6)}};
 if(!q.exec("SELECT id,title,source,created_at,url,en FROM articles ORDER BY created_at DESC,id DESC")){fail("文章讀取失敗");return;}
 while(q.next())a<<QVariantMap{{"id",q.value(0)},{"title",q.value(1)},{"source",q.value(2)},{"created_at",q.value(3)},{"urlKey",cacheUrl(q.value(4).toString())},{"hash",QString::fromLatin1(QCryptographicHash::hash(q.value(5).toString().toUtf8(),QCryptographicHash::Sha256).toHex())}};
 saved=a;dbWords=words;msg=QString("SQLite 已載入｜%1 單字・%2 文章").arg(words.size()).arg(saved.size());updateCombined();
}
bool MemoryDb::store(QSqlDatabase&d,QVariantMap a,QVariantList words){
 QString title=a.value("title").toString().trimmed(),url=a.value("url").toString(),source=a.value("source").toString(),model=a.value("model").toString();
 auto pairs=a.value("paragraphs").toList();QStringList en,zh;bool translated=true;for(auto v:pairs){auto m=v.toMap();auto p=m.value("en").toString();if(p.trimmed().isEmpty())return false;en<<p;auto z=m.value("zh").toString();zh<<z;if(z.trimmed().isEmpty())translated=false;}
 QString body=en.join("\n\n"),chinese=translated?zh.join("\n\n"):QString("");
 if(title.isEmpty()||body.isEmpty()||!d.transaction())return false;
 auto abort=[&](){d.rollback();return false;};qint64 id=0;QString savedTitle;
 {QSqlQuery q(d);q.prepare("SELECT id,title FROM articles WHERE url=? AND en=? ORDER BY id DESC LIMIT 1");q.addBindValue(url);q.addBindValue(body);if(!q.exec())return abort();if(q.next()){id=q.value(0).toLongLong();savedTitle=q.value(1).toString();}}
 if(!id){QSqlQuery q(d);q.prepare("INSERT INTO articles(title,url,en,zh,source) VALUES(?,?,?,?,?)");for(auto v:QVariantList{title,url,body,chinese,source})q.addBindValue(v);if(!q.exec())return abort();id=q.lastInsertId().toLongLong();savedTitle=title;}
 else if(translated&&!exec(d,"UPDATE articles SET zh=? WHERE id=? AND TRIM(COALESCE(zh,''))=''",{chinese,id}))return abort();
 // Existing segment alignment is never overwritten. New segments are added only for a new or unsegmented article.
 bool noSegments=false;{QSqlQuery q(d);q.prepare("SELECT COUNT(*) FROM article_segments WHERE article_id=?");q.addBindValue(id);if(!q.exec()||!q.next())return abort();noSegments=q.value(0).toInt()==0;}
 if(noSegments){for(int i=0;i<en.size();++i)if(!exec(d,"INSERT INTO article_segments(article_id,segment_index,english_text,chinese_text) VALUES(?,?,?,?)",{id,i,en[i],zh[i]}))return abort();}
 else if(translated){for(int i=0;i<en.size();++i)if(!exec(d,"UPDATE article_segments SET chinese_text=? WHERE article_id=? AND segment_index=? AND english_text=? AND TRIM(COALESCE(chinese_text,''))=''",{zh[i],id,i,en[i]}))return abort();}
 QString hash=QString::fromLatin1(QCryptographicHash::hash(body.toUtf8(),QCryptographicHash::Sha256).toHex());
 if(translated&&completeAnalysis(a)){
  QJsonObject result{{"headline_zh",a.value("headlineZh").toString()},{"summary_zh",a.value("summary").toString()}};
  QJsonArray trs;for(int i=0;i<zh.size();++i)trs.append(QJsonObject{{"segment_index",i},{"zh",zh[i]}});result["segment_translations"]=trs;
  QString json=QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
  if(!exec(d,"INSERT INTO analyses(article_id,content_hash,model,result_json,created_at) SELECT ?,?,?,?,datetime('now') WHERE NOT EXISTS(SELECT 1 FROM analyses WHERE article_id=? AND content_hash=? AND model=? AND result_json=?)",{id,hash,model,json,id,hash,model,json}))return abort();
 }
 for(const auto& item:words){
  auto word=item.toMap();
  QString w=word.value("word").toString().trimmed(),meaning=word.value("zh").toString().trimmed();if(w.isEmpty()||meaning.isEmpty())return abort();
  auto kk=word.value("kk").toString(),pos=word.value("pos").toString(),ex=word.value("example_en").toString(),exzh=word.value("example_zh").toString(),form=word.value("word_form").toString();
  if(!exec(d,"INSERT INTO vocab(word,kk,pos,zh,example,source_title,word_form,example_zh,updated_at) VALUES(?,?,?,?,?,?,?,?,datetime('now')) ON CONFLICT(word) DO UPDATE SET kk=CASE WHEN TRIM(COALESCE(vocab.kk,''))='' THEN excluded.kk ELSE vocab.kk END,pos=CASE WHEN TRIM(COALESCE(vocab.pos,''))='' THEN excluded.pos ELSE vocab.pos END,zh=CASE WHEN TRIM(COALESCE(vocab.zh,''))='' THEN excluded.zh ELSE vocab.zh END,example=CASE WHEN TRIM(COALESCE(vocab.example,''))='' THEN excluded.example ELSE vocab.example END,example_zh=CASE WHEN TRIM(COALESCE(vocab.example_zh,''))='' THEN excluded.example_zh ELSE vocab.example_zh END,word_form=CASE WHEN TRIM(COALESCE(vocab.word_form,''))='' THEN excluded.word_form ELSE vocab.word_form END,source_title=CASE WHEN TRIM(COALESCE(vocab.source_title,''))='' THEN excluded.source_title ELSE vocab.source_title END,updated_at=excluded.updated_at",{w,kk,pos,meaning,ex,savedTitle,form,exzh}))return abort();
  if(!exec(d,"INSERT OR IGNORE INTO article_vocab(article_title,word,kk,pos,zh,example) SELECT ?,word,kk,pos,zh,example FROM vocab WHERE word=? COLLATE NOCASE",{savedTitle,w}))return abort();
 }
 if(completeAnalysis(a)){
  if(!words.isEmpty()||!a.contains("vocabulary"))a["vocabulary"]=words;
  a["aiComplete"]=true;
  const QString json=QString::fromUtf8(QJsonDocument::fromVariant(a).toJson(QJsonDocument::Compact));
  QSet<QString> aliases{cacheUrl(url),cacheUrl(a.value("feedUrl").toString())};aliases.remove(QString());
  if(!cacheTable(d))return abort();
  for(const auto&alias:aliases)if(!exec(d,"INSERT INTO morningbrief_analysis_cache(url,title,article_id,content_hash,snapshot_json) VALUES(?,?,?,?,?) ON CONFLICT(url,title) DO UPDATE SET article_id=excluded.article_id,content_hash=excluded.content_hash,snapshot_json=excluded.snapshot_json",{alias,title.simplified().toCaseFolded(),id,hash,json}))return abort();
 }
 if(!d.commit())return abort();return true;
}
bool MemoryDb::saveArticle(QVariantMap a,QVariantMap word){
 QVariantList words=word.isEmpty()?a.value("vocabulary").toList():QVariantList{word};
 if(!valid||!store(db,a,words)){
  const bool ok=enqueueArticle(a,words);msg=ok?"文章已收藏｜待補存 SQLite":"收藏暫存失敗";updateCombined();return ok;
 }
 updateLists();msg="文章已保存至 SQLite";emit changed();return true;
}
QVariantMap MemoryDb::cached(QSqlDatabase&d,const QString&url,const QString&title){
 const auto key=cacheUrl(url);if(key.isEmpty()||title.trimmed().isEmpty())return {};
 QSqlQuery q(d);
 q.prepare("SELECT c.snapshot_json,c.content_hash,a.en FROM morningbrief_analysis_cache c JOIN articles a ON a.id=c.article_id WHERE c.url=? AND c.title=?");
 q.addBindValue(key);q.addBindValue(title.simplified().toCaseFolded());
 if(q.exec()&&q.next()){
  auto a=QJsonDocument::fromJson(q.value(0).toString().toUtf8()).toVariant().toMap();
  const auto hash=q.value(1).toString(),stored=QString::fromLatin1(QCryptographicHash::hash(q.value(2).toString().toUtf8(),QCryptographicHash::Sha256).toHex());
  if(completeAnalysis(a)&&sameTitle(a.value("title").toString(),title)&&bodyHash(a.value("paragraphs").toList())==hash&&stored==hash)return a;
 }
 q.prepare("SELECT a.id,a.title,a.url,a.source,a.en,n.model,n.result_json,n.content_hash FROM articles a JOIN analyses n ON n.article_id=a.id WHERE a.url=? OR a.url=? OR a.url LIKE ? ESCAPE '!' ORDER BY n.id DESC");
 QString prefix=key;prefix.replace("!","!!");prefix.replace("%","!%");prefix.replace("_","!_");
 q.addBindValue(url);q.addBindValue(key);q.addBindValue(prefix+"?%");
 if(!q.exec())return {};
 while(q.next()){
  if(cacheUrl(q.value(2).toString())!=key||!sameTitle(q.value(1).toString(),title))continue;
  const QString body=q.value(4).toString();
  const QString hash=QString::fromLatin1(QCryptographicHash::hash(body.toUtf8(),QCryptographicHash::Sha256).toHex());
  if(hash!=q.value(7).toString())continue;
  auto o=QJsonDocument::fromJson(q.value(6).toString().toUtf8()).object();
  auto tr=o.value("segment_translations").toArray();QVariantList p;QStringList en;
  QSqlQuery seg(d);seg.prepare("SELECT segment_index,english_text FROM article_segments WHERE article_id=? ORDER BY segment_index");seg.addBindValue(q.value(0));if(!seg.exec())continue;
  bool aligned=true;while(seg.next()){if(seg.value(0).toInt()!=en.size()){aligned=false;break;}en<<seg.value(1).toString();}
  if(!aligned||en.isEmpty()||en.join("\n\n")!=body||tr.size()!=en.size())continue;
  QMap<int,QString> translations;for(auto v:tr){auto t=v.toObject();int i=t.value("segment_index").toInt(-1);auto z=t.value("zh").toString().trimmed();if(i<0||i>=en.size()||translations.contains(i)||z.isEmpty()){aligned=false;break;}translations[i]=z;}
  if(!aligned||translations.size()!=en.size())continue;
  for(int i=0;i<en.size();++i)p<<QVariantMap{{"en",en[i]},{"zh",translations[i]}};
  QVariantMap a{{"title",q.value(1)},{"url",q.value(2)},{"source",q.value(3)},{"model",q.value(5)},{"paragraphs",p},{"summary",o.value("summary_zh").toString()},{"headlineZh",o.value("headline_zh").toString()},{"aiComplete",true}};
  QVariantList words;QSqlQuery w(d);
  w.prepare("SELECT v.word,v.kk,v.pos,v.zh,v.example,v.example_zh,v.word_form FROM vocab v JOIN article_vocab av ON av.word=v.word COLLATE NOCASE WHERE av.article_title=? AND (SELECT COUNT(*) FROM articles WHERE title=?)=1 ORDER BY v.id DESC");
  w.addBindValue(a.value("title"));w.addBindValue(a.value("title"));
  if(w.exec())while(w.next())words<<QVariantMap{{"word",w.value(0)},{"kk",w.value(1)},{"pos",w.value(2)},{"zh",w.value(3)},{"example_en",w.value(4)},{"example_zh",w.value(5)},{"word_form",w.value(6)}};
  a["vocabulary"]=words;if(completeAnalysis(a))return a;
 }
 return {};
}
QVariantMap MemoryDb::findAnalysis(const QString&url,const QString&title){
 const auto key=cacheUrl(url);if(key.isEmpty())return {};
 if(valid&&permission()){auto a=cached(db,url,title);if(!a.isEmpty()){a["cacheSource"]="SQLite";return a;}}
 for(qsizetype i=pendingAutosaves.size();i>0;--i){
  auto entry=pendingAutosaves.at(i-1).toMap();auto a=entry.value("article").toMap();
  if(!sameTitle(a.value("title").toString(),title)||!completeAnalysis(a))continue;
  if(cacheUrl(a.value("url").toString())!=key&&cacheUrl(a.value("feedUrl").toString())!=key)continue;
  a["vocabulary"]=entry.value("words");a["aiComplete"]=true;a["cacheSource"]="待補存紀錄";return a;
 }
 return {};
}
QVariantMap MemoryDb::loadArticle(qint64 id){
 if(id<0){auto i=-id-1;if(i>=pendingAutosaves.size())return {};auto entry=pendingAutosaves.at(i).toMap();auto a=entry.value("article").toMap();a["vocabulary"]=entry.value("words");a["aiComplete"]=completeAnalysis(a);a["cacheSource"]="待補存紀錄";return a;}
 if(!valid)return {};QSqlQuery q(db);q.prepare("SELECT title,url,source,en,zh FROM articles WHERE id=?");q.addBindValue(id);if(!q.exec()||!q.next())return {};
 QVariantMap a{{"title",q.value(0)},{"url",q.value(1)},{"source",q.value(2)}};
 auto hit=cached(db,a.value("url").toString(),a.value("title").toString());if(!hit.isEmpty()){hit["cacheSource"]="SQLite";return hit;}
 QString body=q.value(3).toString(),translation=q.value(4).toString();QVariantList p;
 q.prepare("SELECT english_text,chinese_text FROM article_segments WHERE article_id=? ORDER BY segment_index");q.addBindValue(id);if(q.exec())while(q.next())p<<QVariantMap{{"en",q.value(0)},{"zh",q.value(1)}};
 if(p.isEmpty()&&!body.isEmpty())p<<QVariantMap{{"en",body},{"zh",translation}};
 if(!translation.isEmpty()){bool missing=false;for(auto v:p)if(v.toMap().value("zh").toString().isEmpty())missing=true;if(missing)p=QVariantList{QVariantMap{{"en",body},{"zh",translation}}};}
 a["paragraphs"]=p;
 q.prepare("SELECT result_json FROM analyses WHERE article_id=? ORDER BY id DESC LIMIT 1");q.addBindValue(id);if(q.exec()&&q.next()){auto o=QJsonDocument::fromJson(q.value(0).toString().toUtf8()).object();a["summary"]=o.value("summary_zh").toString();a["headlineZh"]=o.value("headline_zh").toString();}
 QVariantList words;q.prepare("SELECT v.word,v.kk,v.pos,v.zh,v.example,v.example_zh FROM vocab v JOIN article_vocab av ON av.word=v.word COLLATE NOCASE WHERE av.article_title=? ORDER BY v.id DESC");q.addBindValue(a.value("title"));if(q.exec())while(q.next())words<<QVariantMap{{"word",q.value(0)},{"kk",q.value(1)},{"pos",q.value(2)},{"zh",q.value(3)},{"example_en",q.value(4)},{"example_zh",q.value(5)}};a["vocabulary"]=words;return a;
}
bool MemoryDb::selfTest(){
 bool ok=false;{
  auto d=QSqlDatabase::addDatabase("QSQLITE","memory_fixture");d.setDatabaseName(":memory:");
  if(d.open()&&exec(d,"CREATE TABLE articles(id INTEGER PRIMARY KEY,title TEXT,url TEXT,en TEXT,zh TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP,source TEXT)")&&exec(d,"CREATE TABLE vocab(id INTEGER PRIMARY KEY,word TEXT COLLATE NOCASE UNIQUE,kk TEXT,pos TEXT,zh TEXT,example TEXT,source_title TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP,word_form TEXT,example_zh TEXT,updated_at TEXT)")&&exec(d,"CREATE TABLE article_vocab(article_title TEXT,word TEXT COLLATE NOCASE,kk TEXT,pos TEXT,zh TEXT,example TEXT,PRIMARY KEY(article_title,word))")&&exec(d,"CREATE TABLE article_segments(article_id INTEGER,segment_index INTEGER,english_text TEXT,chinese_text TEXT,UNIQUE(article_id,segment_index))")&&exec(d,"CREATE TABLE analyses(id INTEGER PRIMARY KEY,article_id INTEGER,content_hash TEXT,model TEXT,result_json TEXT,created_at TEXT)")&&exec(d,"INSERT INTO vocab(word,zh) VALUES('margin','原有釋義')")){
   QVariantMap a{{"title","Fixture"},{"url","https://example.com"},{"source","fixture"},{"paragraphs",QVariantList{QVariantMap{{"en","Operating margin."},{"zh","營業利益率。"}}}}};
   a["summary"]="fixture summary";a["aiComplete"]=true;a["feedUrl"]="https://news.google.com/rss/articles/fixture?oc=5";
   QVariantMap w{{"word","margin"},{"zh","新釋義"}};
   QVariantMap w2{{"word","liquidity"},{"zh","流動性"}};
   ok=compatible(d)&&store(d,a,QVariantList{w,w2})&&store(d,a,QVariantList{w,w2});
   QSqlQuery q(d);ok=ok&&q.exec("SELECT COUNT(*) FROM vocab")&&q.next()&&q.value(0).toInt()==2;
   ok=ok&&q.exec("SELECT zh FROM vocab WHERE word=\'margin\'")&&q.next()&&q.value(0).toString()=="原有釋義";
   ok=ok&&q.exec("SELECT COUNT(*) FROM articles")&&q.next()&&q.value(0).toInt()==1;
   ok=ok&&q.exec("SELECT COUNT(*) FROM article_vocab")&&q.next()&&q.value(0).toInt()==2;
   ok=ok&&aiTable(d)&&writeAi(d,"fixture-key-one","fixture-model")&&readAi(d).value("key").toString()=="fixture-key-one";
   ok=ok&&writeAi(d,"fixture-key-two","fixture-model-2")&&readAi(d).value("key").toString()=="fixture-key-two"&&readAi(d).value("model").toString()=="fixture-model-2"&&!writeAi(d,"","fixture");
   ok=ok&&q.exec("SELECT COUNT(*) FROM morningbrief_ai_settings")&&q.next()&&q.value(0).toInt()==1;
   ok=ok&&q.exec("SELECT COUNT(*) FROM vocab")&&q.next()&&q.value(0).toInt()==2;
   auto hit=cached(d,"https://news.google.com/articles/fixture?hl=en","Fixture");
   ok=ok&&completeAnalysis(hit)&&hit.value("vocabulary").toList().size()==2&&cached(d,"https://example.com?utm_source=rss","Fixture").value("summary").toString()=="fixture summary"&&cached(d,"https://example.com","Different title").isEmpty();
   ok=ok&&exec(d,"DELETE FROM morningbrief_analysis_cache")&&completeAnalysis(cached(d,"https://example.com","Fixture"));
   QVariantMap empty=a;empty["title"]="No words";empty["url"]="https://example.com/empty";empty["feedUrl"]="";ok=ok&&store(d,empty,{})&&completeAnalysis(cached(d,"https://example.com/empty","No words"));
   QVariantMap w3{{"word","rollback_fixture"},{"zh","測試"}},bad{{"word","invalid"}};
   ok=ok&&!store(d,a,QVariantList{w3,bad})&&q.exec("SELECT COUNT(*) FROM vocab WHERE word=\'rollback_fixture\'")&&q.next()&&q.value(0).toInt()==0;
  }d.close();
 }QSqlDatabase::removeDatabase("memory_fixture");
 // Exercise actual migration, including data committed to a WAL and no-overwrite.
 QTemporaryDir migrationDir;
 if(!migrationDir.isValid())return false;
 const QString oldPath=migrationDir.filePath("old.sqlite"),newPath=migrationDir.filePath("Documents/DaFuGui/finance_english_memory.sqlite");
 {
  auto old=QSqlDatabase::addDatabase("QSQLITE","migration_fixture");
  old.setDatabaseName(oldPath);
  ok=ok&&old.open()&&exec(old,"PRAGMA journal_mode=WAL")&&exec(old,"CREATE TABLE articles(id INTEGER PRIMARY KEY,title TEXT,url TEXT,en TEXT,zh TEXT,source TEXT,created_at TEXT)")&&exec(old,"CREATE TABLE vocab(id INTEGER PRIMARY KEY,word TEXT,kk TEXT,pos TEXT,zh TEXT,example TEXT,source_title TEXT,created_at TEXT)")&&exec(old,"CREATE TABLE article_vocab(article_title TEXT,word TEXT,kk TEXT,pos TEXT,zh TEXT,example TEXT)")&&exec(old,"INSERT INTO vocab(word,zh) VALUES('yield','殖利率')")&&aiTable(old)&&writeAi(old,"fixture-key","fixture-model");
  ok=ok&&migrateDatabase(oldPath,newPath)&&QFile::exists(oldPath)&&!migrateDatabase(oldPath,newPath);
  old.close();
 }
 QSqlDatabase::removeDatabase("migration_fixture");
 {
  auto copied=QSqlDatabase::addDatabase("QSQLITE","migration_check");
  copied.setDatabaseName(newPath);copied.setConnectOptions("QSQLITE_OPEN_READONLY");
  ok=ok&&copied.open()&&compatible(copied)&&readAi(copied).value("key").toString()=="fixture-key";
  {QSqlQuery q(copied);ok=ok&&q.exec("SELECT zh FROM vocab WHERE word='yield'")&&q.next()&&q.value(0).toString()=="殖利率";}
  copied.close();
 }
 QSqlDatabase::removeDatabase("migration_check");
 QTemporaryDir folderFixture;
 const QString missing=folderFixture.filePath("Documents/DaFuGui/finance_english_memory.sqlite");
 ok=ok&&folderFixture.isValid()&&ensureFolder(missing)&&QFileInfo(QFileInfo(missing).absolutePath()).isDir()&&!QFile::exists(missing)&&ensureFolder(missing)&&!QFile::exists(missing);
 qInfo()<<"Shared SQLite and Documents migration fixture"<<(ok?"PASS":"FAIL");return ok;
}
