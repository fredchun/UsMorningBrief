#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QIcon>
#include "market.h"
#include "brief.h"
#include "newsfeed.h"
#include "articlereader.h"
#include "memorydb.h"
int main(int argc,char **argv){QGuiApplication app(argc,argv);app.setApplicationName("UsMorningBrief");app.setApplicationVersion(QStringLiteral(MORNING_VERSION));app.setOrganizationName("Fred");app.setWindowIcon(QIcon(":/Morning-icon.png"));Market market;if(app.arguments().contains("--self-test"))return (market.selfTest()&&NewsFeed::selfTest()&&ArticleReader::selfTest()&&MemoryDb::selfTest())?0:1;Brief brief(&market);ArticleReader reader(&market);MemoryDb memory(&brief);QQuickStyle::setStyle("Basic");QQmlApplicationEngine engine;engine.rootContext()->setContextProperty("market",&market);engine.rootContext()->setContextProperty("brief",&brief);engine.rootContext()->setContextProperty("articleReader",&reader);engine.rootContext()->setContextProperty("memoryDb",&memory);engine.loadFromModule("Fred.MorningBrief","Main");if(engine.rootObjects().isEmpty())return 1;return app.exec();}
