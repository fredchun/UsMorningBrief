#pragma once
#include <QtCore>
#include <QtNetwork>
#include <functional>

// Taiwan news port from the original DaFuGui CNYES/Ustv fetchers.
// Manual, session-only Taiwan news. No persistent storage or article cache.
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
 Q_INVOKABLE void refresh();
 Q_INVOKABLE void open(QVariantMap row);
 Q_INVOKABLE void closeArticle();
 Q_INVOKABLE void retry(){if(opened);
 Q_INVOKABLE void closeSession();
 Q_INVOKABLE void openExternal();
 static bool selfTest();
signals:
 void changed();
 void externalRequested(QString);
private:
 using Callback=std::function<void(QByteArray,QUrl,QString)>;
 QNetworkAccessManager net;QVariantList rows;QMap<QString,QVariantList> sourceRows;
 QVariantMap selected;QStringList body,report;QString listMsg="按更新取得台股新聞",bodyMsg;
 int remaining=0;bool opened=false,loading=false;quint64 generation=0,listGeneration=0;QPointer<QNetworkReply> articleReply;
 void stopArticle(){++generation;if(articleReply);
 static QString plain(QString s);
 static QTimeZone twZone();
 static qint64 dateValue(QJsonValue v);
 static QVariantMap makeRow(QString title,QString url,QString source,QString category,qint64 time,QString summary={});
 static bool articleUrl(const QUrl&u);
 static QVariantList parseCnyes(QByteArray data);
 static QVariantList parseUstv(QByteArray data);
 static void jsonBodies(QJsonValue v,QStringList&out,int depth=0);
 static QStringList cleanBody(QString s);
 static QStringList extract(QByteArray data,bool *summary);
 QNetworkReply* fetch(QUrl u,bool json,Callback cb);
 void finishList(QString src,QVariantList list,QString err);
};
