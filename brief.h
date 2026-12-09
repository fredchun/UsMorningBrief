#pragma once
#include <QtCore>
#include "market.h"
#include "newsfeed.h"
class Brief:public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantList news READ news NOTIFY changed)
 Q_PROPERTY(QVariantList vocab READ vocab NOTIFY changed)
 Q_PROPERTY(bool newsBusy READ newsBusy NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString route READ route NOTIFY routeChanged)
public:
 explicit Brief(Market*,QObject* parent=nullptr);
 QVariantList news()const{return ranked;}
 QVariantList vocab()const{return words;}
 void setDbWords(QVariantList v){words=v;widgetWordsDirty=true;publish();emit changed();}
 bool newsBusy()const{return fetching;}
 Q_INVOKABLE void refreshNews();
 QString status()const{return message;}
 QString route()const{return pendingRoute;}
 Q_INVOKABLE void openUrl(QString);
 Q_INVOKABLE void speak(QString);
 Q_INVOKABLE void clearRoute(){pendingRoute.clear();emit routeChanged();}
signals: void changed();void routeChanged();
private:
 NewsFeed feed;bool fetching=false;
 Market* market;QVariantList headlines,ranked,words;QVariantMap cachedMarket;QString message,pendingRoute,storage;QTimer routeTimer;bool wasBusy=false,widgetWordsDirty=false;
 void load();void save();void rankNews();void publish();void pollRoute();
};
