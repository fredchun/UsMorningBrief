#pragma once
#include <QtCore>
#include <QtSql>
class Brief;
class MemoryDb:public QObject {
 Q_OBJECT
 Q_PROPERTY(QString autoSaveStatus READ autoSaveStatus NOTIFY changed)
 Q_PROPERTY(bool ready READ ready NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QVariantList articles READ articles NOTIFY changed)
 Q_PROPERTY(bool permission READ permission NOTIFY changed)
 Q_PROPERTY(int pendingCount READ pendingCount NOTIFY changed)
public:
 explicit MemoryDb(Brief*,QObject* parent=nullptr);
 ~MemoryDb();
 bool ready()const{return valid;}
 bool permission()const;
 QString status()const{return msg;}
 QString autoSaveStatus()const{return autoMsg;}
 void autoSave(QVariantMap article,QVariantList words);
 QVariantMap aiSettings() const;
 bool saveAiSettings(const QString& key,const QString& model);
 QVariantList articles()const{return combinedArticles;}
 int pendingCount()const{return int(pendingAutosaves.size());}
 QVariantMap findAnalysis(const QString& url,const QString& title);
 Q_INVOKABLE void refresh();
 Q_INVOKABLE void grant();
 Q_INVOKABLE void reload();
 Q_INVOKABLE bool saveArticle(QVariantMap article,QVariantMap word={});
 Q_INVOKABLE QVariantMap loadArticle(qint64 id);
 static bool selfTest();
signals:void changed();
private:
 Brief* brief;
 QSqlDatabase db;
 QString path,msg,autoMsg,pendingPath;
 QVariantList pendingAutosaves;
 bool persistPending();
 void flushAutosaves();
 bool valid=false;
 QVariantList saved,dbWords,combinedArticles;
 void updateCombined();
 bool enqueueArticle(QVariantMap article,QVariantList words);
 bool openExisting();
 static bool ensureFolder(const QString& databasePath);
 bool initializeDatabase(const QString& destination);
 bool schema(QSqlDatabase&);
 bool fail(QString);
 void updateLists();
 static bool compatible(QSqlDatabase&);
 static bool migrateDatabase(const QString& source,const QString& dest);
 static bool store(QSqlDatabase&,QVariantMap,QVariantList);
 static QVariantMap cached(QSqlDatabase&,const QString&,const QString&);
};
