#pragma once
#include <QtCore>
#include <QtNetwork>
#include <functional>
class Market : public QObject {
 Q_OBJECT
 Q_PROPERTY(QVariantList groups READ groups CONSTANT)
 Q_PROPERTY(QVariantList pages READ pages CONSTANT)
 Q_PROPERTY(QVariantMap quotes READ quotes NOTIFY changed)
 Q_PROPERTY(QVariantMap roundQuotes READ roundQuotes NOTIFY changed)
 Q_PROPERTY(bool busy READ busy NOTIFY changed)
 Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
 Q_PROPERTY(QString status READ status NOTIFY changed)
 Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY changed)
 Q_PROPERTY(QVariantMap core READ core NOTIFY changed)
public:
 explicit Market(QObject *parent=nullptr);
 QVariantList groups() const {return cfg.value("GROUPS").toList();}
 QVariantList pages() const {return cfg.value("PAGES").toList();}
 QVariantMap quotes() const {return saved;}
 QVariantMap roundQuotes() const {return current;}
 bool busy() const {return active;}
 bool loaded() const {return done;}
 QString status() const {return message;}
 QString diagnostics() const {return notes.join('\n');}
 QVariantMap core() const;
 Q_INVOKABLE QString usQuoteTarget() const;
 Q_INVOKABLE bool usQuoteReady(QVariantMap q) const;
 Q_INVOKABLE QString asiaExpected(QString s) const;
 Q_INVOKABLE QString asiaQuoteTarget(QString s) const;
 Q_INVOKABLE void refresh();
 Q_INVOKABLE void verify();
 Q_INVOKABLE QString auditReport() const;
 Q_INVOKABLE void copyAudit() const;
 Q_INVOKABLE QString format(double value,int decimals,bool sign=false) const;
 Q_INVOKABLE QString stamp(QVariantMap q) const;
 bool selfTest();
signals: void changed();
private:
 using Rows=QList<QStringList>;
 using Pairs=QList<QPair<QString,QString>>;
 using Callback=std::function<void(QByteArray,QString,int)>;
 struct Job {QUrl url; Callback cb; bool us=false;};
 QNetworkAccessManager net;
 QVariantMap cfg,saved,current,kinds;
 QVariantMap auditResults;
 bool auditing=false;
 bool stockQWebPending=false; int stockQSerial=0;
 QString structural(QString s,QVariantMap q) const;
 QString unit(QString s,QVariantMap q) const;
 void compareAudit(QString s,QVariantMap q,QString source);
 void finishAudit();
 QStringList notes; QString message=QStringLiteral("請按「更新」下載行情");
 bool active=false,done=false,usBlocked=false; int inflight=0,usInflight=0,stage=0,cboeAttempts=0; QQueue<Job> queue;
 QDateTime now() const {return fixedNow.isValid()?fixedNow:QDateTime::currentDateTimeUtc();}
 QDateTime fixedNow;
 void enqueue(QString url,Callback cb,bool us=false); void pump(); void advance(); void finish();
 void fred(QStringList syms,bool retry=false); void frank(); void twse(); void special(); void usStocks(); void cboeNext(); void anueFallback(); void commodityFallback(); void indexBackup(); void lastChance(); void refreshStaleUS(); void retryStaleIndices(); void yahooPrimary(bool stocksOnly); bool isTaiwanDR(QString s) const; QVariantMap stockAnalysisClose(QString s,QString html,QString target) const; void stockAnalysisPrimaryStocks(); void yahooAsia(); void startStockQBrowser(); void stockQAsiaPrimary(int attempt=0); void parseStockQAsia(QString html); bool asiaQuoteReady(QString s) const; QVariantMap stockQAsia(QString s,QStringList row) const; QVariantMap yahooAsiaQuote(QString s,QByteArray bytes,QString target) const; QVariantMap yahooAsiaClose(QString s,QByteArray bytes,QString target) const; QVariantMap yahooIndexClose(QString s,QByteArray bytes,QString target) const; static Pairs historyTable(QString html,QString valueName);
 QStringList missing() const; void merge(QString s,QVariantMap q); void note(QString s,QString e);
 void investingIndicesNext(QStringList todo,QString target);
 void nasdaqIndicesNext(QStringList todo,QString target);
 void stockAnalysisNext(QStringList todo,QString target);
 void usStocksNext(QStringList todo,QString target);
 QVariantMap investingIndexClose(QString s,QString html,QString target) const;
 QVariantMap nasdaqOverview(QString s,QString html,QString target) const;
 QVariantMap yahooUSQuote(QString s,QByteArray bytes) const;
 QVariantMap daily(QString s,Pairs p,QString source,bool ref=false) const;
 QVariantMap snapshot(QString s,double price,double prev,QDateTime ts,QString source) const;
 QVariantMap anueRow(QString s,QString date,QString price,QString change,QString pct) const;
 QVariantMap anueUS(QString s,QString html) const;
 QVariantMap commodity(QString s,QString html) const;
 QVariantMap anueTable(QString mode,QString html,QStringList wanted) const;
 static Rows csv(QString t); static Pairs csvPairs(QString t,QString column); static Rows htmlRows(QString t);
 static QString decode(QByteArray b); static QString clean(QString t); static QDate day(QString s); static double num(QVariant v); static QVariant json(QByteArray b);
 static QTimeZone tw(); static QTimeZone ny();
};
