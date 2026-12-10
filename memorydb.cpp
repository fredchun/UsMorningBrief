#include "memorydb.h"
#include "brief.h"
#include <QGuiApplication>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QCoreApplication>
#endif
namespace {
bool exec(QSqlDatabase&db,const QString&sql,const QVariantList&vals={}){
 QSqlQuery q(db);if(!q.prepare(sql))return false;for(auto v:vals)q.addBindValue(v);return q.exec();
}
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
 legacyPath=QJniObject::callStaticObjectMethod(storageClass,"legacyPath","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();
#else
 path=QDir::homePath()+"/DaFuGui/Data/finance_english_memory.sqlite";
#endif
 pendingPath=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/pending-vocab-save.json";
 {QFile file(pendingPath);if(file.open(QIODevice::ReadOnly)){auto doc=QJsonDocument::fromJson(file.readAll());if(doc.isArray())pendingAutosaves=doc.toVariant().toList();}}
 if(!pendingAutosaves.isEmpty())autoMsg=QString("待自動補存 %1 篇").arg(pendingAutosaves.size());
 db=QSqlDatabase::addDatabase("QSQLITE","morning_shared");
 db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
 poll.setInterval(800);connect(&poll,&QTimer::timeout,this,[this]{
#ifdef Q_OS_ANDROID
  if(QGuiApplication::applicationState()!=Qt::ApplicationActive)return;
  auto c=context();auto s=QJniObject::callStaticObjectMethod(storageClass,"takeImport","(Landroid/content/Context;)Ljava/lang/String;",c.object<jobject>()).toString();
  if(s=="ok"){
   QString tmp=path+".incoming";bool safe=false;
   {auto check=QSqlDatabase::addDatabase("QSQLITE","morning_import_check");check.setDatabaseName(tmp);check.setConnectOptions("QSQLITE_OPEN_READONLY");safe=check.open()&&compatible(check);if(safe){QSqlQuery q(check);safe=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";}check.close();}
   QSqlDatabase::removeDatabase("morning_import_check");
   if(safe&&!QFile::exists(path)&&QFile::rename(tmp,path)){refresh();return;}
   QFile::remove(tmp);fail("匯入失敗：格式不相容、資料庫已存在或無法寫入；原庫不動");return;
  }else if(!s.isEmpty()){fail(s);return;}
#endif
  if(!valid&&permission()&&(!storageChecked||QFile::exists(path)))refresh();
 });poll.start();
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
void MemoryDb::createNew(){
 if(!permission()){grant();return;}
 if(QFile::exists(path)||QFileInfo(legacyPath).isFile()){refresh();return;}
 if(path.isEmpty()||!QDir().mkpath(QFileInfo(path).absolutePath())){fail("無法建立 Documents/DaFuGui");return;}
 QTemporaryDir temp(QFileInfo(path).absolutePath()+"/.morning-new-XXXXXX");
 if(!temp.isValid()){fail("無法建立暫存資料庫");return;}
 const QString snapshot=temp.filePath("new.sqlite");bool ok=false;
 {
  auto fresh=QSqlDatabase::addDatabase("QSQLITE","morning_new_db");
  fresh.setDatabaseName(snapshot);
  ok=fresh.open()&&exec(fresh,"CREATE TABLE articles(id INTEGER PRIMARY KEY,title TEXT,url TEXT,en TEXT,zh TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP,source TEXT)")
    &&exec(fresh,"CREATE TABLE vocab(id INTEGER PRIMARY KEY,word TEXT COLLATE NOCASE UNIQUE,kk TEXT,pos TEXT,zh TEXT,example TEXT,source_title TEXT,created_at TEXT DEFAULT CURRENT_TIMESTAMP)")
    &&exec(fresh,"CREATE TABLE article_vocab(article_title TEXT,word TEXT COLLATE NOCASE,kk TEXT,pos TEXT,zh TEXT,example TEXT,PRIMARY KEY(article_title,word))")
    &&schema(fresh)&&compatible(fresh);
  fresh.close();
 }
 QSqlDatabase::removeDatabase("morning_new_db");
 if(!ok||QFile::exists(path)||QFileInfo(legacyPath).isFile()||!QFile::rename(snapshot,path)){fail("建立失敗；未覆寫任何原庫");return;}
 refresh();
}
void MemoryDb::importFile(){
 if(!permission()){grant();return;}if(QFile::exists(path)){refresh();return;}
#ifdef Q_OS_ANDROID
 auto c=context();QJniObject::callStaticMethod<void>(storageClass,"pick","(Landroid/content/Context;)V",c.object<jobject>());
#else
 fail("請將原資料庫放入 "+path);
#endif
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
 ok=ok&&aiTable(d);
 if(!ok||!d.commit()){d.rollback();return false;}return true;
}
QVariantMap MemoryDb::aiSettings()const{return valid&&permission()?readAi(db):QVariantMap{};}
bool MemoryDb::saveAiSettings(const QString& key,const QString& model){return valid&&permission()&&writeAi(db,key,model);}
bool MemoryDb::openExisting(){
 if(db.isOpen())db.close();valid=false;
 if(!permission())return fail("請授權共用資料夾存取（Documents/DaFuGui）");
 storageChecked=true;
#ifdef Q_OS_ANDROID
 if(path.isEmpty()||!QDir().mkpath(QFileInfo(path).absolutePath()))return fail("無法建立 Documents/DaFuGui；請檢查權限");
 if(!QFile::exists(path)&&QFileInfo(legacyPath).isFile()&&!migrateDatabase(legacyPath,path))return fail("舊資料庫遷移失敗；原庫保留，可重新整理或匯入備份");
#endif
 if(path.isEmpty()||!QFileInfo(path).isFile())return fail("已授權，但未找到原庫｜可匯入舊庫或建立新庫");
 {QFile file(path);if(!file.open(QIODevice::ReadOnly)||file.read(16)!=QByteArray("SQLite format 3\0",16))return fail("同名檔案不是 SQLite，未修改");}
 db.setDatabaseName(path);if(!db.open())return fail("資料庫無法開啟；請檢查權限");
 bool ok=compatible(db);
 if(ok){QSqlQuery q(db);ok=q.exec("PRAGMA quick_check(1)")&&q.next()&&q.value(0).toString()=="ok";}
 if(!ok||!exec(db,"PRAGMA foreign_keys=ON")||!schema(db)){db.close();return fail("資料庫不相容或無法安全寫入，原資料保留");}
 valid=true;return true;
}
void MemoryDb::refresh(){if(!valid&&!openExisting())return;flushAutosaves();updateLists();}
bool MemoryDb::persistPending(){
 if(pendingAutosaves.isEmpty())return !QFile::exists(pendingPath)||QFile::remove(pendingPath);
 if(!QDir().mkpath(QFileInfo(pendingPath).absolutePath()))return false;
 QSaveFile file(pendingPath);if(!file.open(QIODevice::WriteOnly))return false;
 auto bytes=QJsonDocument::fromVariant(pendingAutosaves).toJson(QJsonDocument::Compact);
 if(file.write(bytes)!=bytes.size())return false;return file.commit();
}
void MemoryDb::autoSave(QVariantMap article,QVariantList words){
 if(words.isEmpty()){autoMsg="本篇無新增候選單字";emit changed();return;}
 QVariantMap entry{{"article",article},{"words",words}};
 if(!pendingAutosaves.contains(entry))pendingAutosaves<<entry;
 bool journalOk=persistPending();
 if(!valid&&!openExisting()){
  autoMsg=journalOk?"單字待存｜授權及原庫就緒後自動補存":"單字尚未儲存｜暫留本次執行，請先授權原庫";
  emit changed();return;
 }
 flushAutosaves();updateLists();
}
void MemoryDb::flushAutosaves(){
 if(!valid||pendingAutosaves.isEmpty())return;
 qsizetype total=0;
 while(!pendingAutosaves.isEmpty()){
  auto entry=pendingAutosaves.first().toMap();auto words=entry.value("words").toList();
  if(!store(db,entry.value("article").toMap(),words)){
   bool ok=persistPending();
   autoMsg=ok?"自動存檔失敗｜待補存，請按重試":"自動存檔失敗｜暫留本次執行，請勿關閉";
   emit changed();return;
  }
  total+=words.size();pendingAutosaves.removeFirst();
 }
 bool cleared=persistPending();
 autoMsg=QString("已自動存檔 %1 字｜重複不新增").arg(total);
 if(!cleared)autoMsg+="｜待存紀錄尚未清除";
 emit changed();
}
void MemoryDb::updateLists(){
 QVariantList words,a;QSqlQuery q(db);
 if(!q.exec("SELECT word,kk,pos,zh,example,example_zh,source_title FROM vocab ORDER BY created_at DESC,id DESC")){fail("單字讀取失敗");return;}
 while(q.next())words<<QVariantMap{{"word",q.value(0)},{"kk",q.value(1)},{"pos",q.value(2)},{"zh",q.value(3)},{"example_en",q.value(4)},{"example_zh",q.value(5)},{"source_title",q.value(6)}};
 if(!q.exec("SELECT id,title,source,created_at FROM articles ORDER BY created_at DESC,id DESC")){fail("文章讀取失敗");return;}
 while(q.next())a<<QVariantMap{{"id",q.value(0)},{"title",q.value(1)},{"source",q.value(2)},{"created_at",q.value(3)}};
 saved=a;brief->setDbWords(words);msg=QString("共用原庫｜%1 單字・%2 文章").arg(words.size()).arg(saved.size());emit changed();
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
 if(translated&&!a.value("summary").toString().isEmpty()){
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
 if(!d.commit())return abort();return true;
}
bool MemoryDb::saveArticle(QVariantMap a,QVariantMap word){if(!valid&&!openExisting())return false;if(!store(db,a,word.isEmpty()?QVariantList{}:QVariantList{word}))return fail("儲存失敗：資料庫交易已回復");updateLists();msg=word.isEmpty()?"文章已保存至共用原庫":"單字已收藏，Widget 已同步";emit changed();return true;}
QVariantMap MemoryDb::loadArticle(qint64 id){
 if(!valid)return {};QSqlQuery q(db);q.prepare("SELECT title,url,source,en,zh FROM articles WHERE id=?");q.addBindValue(id);if(!q.exec()||!q.next())return {};
 QVariantMap a{{"title",q.value(0)},{"url",q.value(1)},{"source",q.value(2)}};QString body=q.value(3).toString(),translation=q.value(4).toString();QVariantList p;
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
 qInfo()<<"Shared SQLite and Documents migration fixture"<<(ok?"PASS":"FAIL");return ok;
}
