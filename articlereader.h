#pragma once
#include <QtCore>
#include <QtNetwork>
#include "market.h"
class MemoryDb;
class ArticleReader:public QObject {
 Q_OBJECT
 Q_PROPERTY(QString title READ title NOTIFY changed)
 Q_PROPERTY(QString source READ source NOTIFY changed)
 Q_PROPERTY(QString url READ url NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString summary READ summary NOTIFY changed)
 Q_PROPERTY(QString headlineZh READ headlineZh NOTIFY changed)
 Q_PROPERTY(QVariantList paragraphs READ paragraphs NOTIFY changed)
 Q_PROPERTY(QVariantList vocabulary READ vocabulary NOTIFY changed)
 Q_PROPERTY(bool busy READ busy NOTIFY changed)
 Q_PROPERTY(bool ready READ ready NOTIFY changed)
 Q_PROPERTY(bool analyzed READ analyzed NOTIFY changed)
 Q_PROPERTY(QString keyStatus READ keyStatus NOTIFY changed)
 Q_PROPERTY(bool keySaved READ keySaved NOTIFY changed)
 Q_PROPERTY(bool keyConfigured READ keyConfigured NOTIFY changed)
 Q_PROPERTY(QString model READ model NOTIFY changed)
public:
 explicit ArticleReader(Market*m,QObject*p=nullptr);
 QString title()const{return headline;} QString source()const{return origin;} QString url()const{return link;}
 QString status()const{return message;} QString summary()const{return analysis;} QString headlineZh()const{return zhTitle;}
 QVariantList paragraphs()const{return pairs;} QVariantList vocabulary()const{return words;}
 bool analyzed()const{return aiComplete;}
 bool busy()const{return working;} bool ready()const{return !original.isEmpty();} bool keyConfigured()const{return !secret.isEmpty();} QString model()const{return modelName;}
 QString keyStatus()const{return secretStatus;}
 bool keySaved()const{return secretSaved;}
 void attachMemory(MemoryDb* db);
 Q_INVOKABLE bool configure(QString key,QString model);
 Q_INVOKABLE void open(QVariantMap row);
 Q_INVOKABLE void reload();
 Q_INVOKABLE void analyze();
 Q_INVOKABLE QVariantMap snapshot()const;
 Q_INVOKABLE void restore(QVariantMap);
 Q_INVOKABLE void cancel(){stop();message="已停止";emit changed();}
 static bool selfTest();
signals:void changed();void analysisCompleted(QVariantMap article,QVariantList vocabulary);
private:
 Market*market;QNetworkAccessManager net;QPointer<QNetworkReply> pending;quint64 generation=0;bool working=false;
 QString headline,origin,link,message,analysis,zhTitle,secret,modelName="deepseek-v4-flash";
 MemoryDb* memory=nullptr;bool secretSaved=false,secretPending=false,settingsLoaded=false;
 QString secretStatus="尚未設定 API Key";
 void syncAiSettings();
 QStringList original;QVariantList pairs,words;
 QString feedUrl;bool aiComplete=false;
 bool restoreLocal(const QString& url);
 struct Attempt{QUrl url;QString kind;QUrl article;QByteArray post;};
 QList<Attempt> queue;QSet<QString> attempted;QStringList failures;QElapsedTimer budget;
 void stop();void fail(QString);void requestArticle(QUrl);void nextArticle();void enqueue(QUrl,QString,QUrl={},QByteArray={},bool=false);void variants(QUrl,bool=false);
 void acceptBody(QStringList,QUrl,QString);
 static QStringList extract(QByteArray);
 static bool result(QJsonObject,const QStringList&,QVariantList&,QVariantList&,QString&,QString&);
};
