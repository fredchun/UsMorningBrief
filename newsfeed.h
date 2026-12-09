#pragma once
#include <QtCore>
#include <QtNetwork>
class NewsFeed : public QObject {
 Q_OBJECT
public:
 explicit NewsFeed(QObject* parent=nullptr):QObject(parent){}
 void refresh();
 static QVariantList parse(QByteArray data,QString source,QString category,bool search,int limit=24);
 static bool selfTest();
signals:
 void progress(QString);
 void completed(QVariantList items,QString report);
private:
 struct Job{QString name,category;QStringList urls;bool search=false,yahooListing=false;int index=0;int count=0;bool good=false;};
 QNetworkAccessManager net;
 QList<Job> jobs;
 QHash<QString,QVariantMap> collected;
 int active=0,next=0,ok=0,failed=0;
 bool busy=false;
 void pump();void request(Job job);void done(Job job);
};
