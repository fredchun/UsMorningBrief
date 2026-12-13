import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: win
    visible: true
    width: Qt.platform.os==="android"?430:1200; height: Qt.platform.os==="android"?780:800
    title: "美股晨間報 " + versionLabel
    readonly property string versionLabel: "R" + Qt.application.version
    color: "#110e10"
    palette.window: "#171314"
    palette.base: "#211b20"
    palette.text: "#f6e6d7"
    palette.windowText: "#eac58b"
    palette.button: "#302023"
    palette.buttonText: "#f6e6d7"
    readonly property bool sectorOpen: sectorDialog.opened&&sectorLoader.status===Loader.Ready&&!!sectorLoader.item
    function openSector(){if(sectorLink)sectorDialog.open()}
    readonly property bool taiwanNewsOpen: taiwanNewsDialog.opened && twNewsLoader.status===Loader.Ready
    function openTaiwanNews(){taiwanNewsDialog.open()}
    property var core: market.core
    property real base: Math.max(21, Math.min(37, width/18))
    property real small: Math.max(15, Math.min(22, base*0.72))
    property real navSize: Math.max(18, Math.min(25, base*0.85))
    // Presentation only; catalog and acquisition remain unchanged.
    property var displayRows: {
        let a=[], seen={}
        let order=[2,3,4,5,6,7,8,9,10,11,12,13,14,1,0]
        for(let i of order){
            let p=market.pages[i]
            if(!p)continue
            let items=[]
            for(let r of p[3]){
                if(i===11 && (r[1]==="DX-Y.NYB"||r[1]==="TWD=X"))continue
                if(seen[r[1]])continue
                seen[r[1]]=true
                items.push({header:false,row:r,kind:p[2]})
            }
            if(items.length){
                a.push({header:true,row:[p[0],"",""],kind:p[2],count:items.length})
                for(let item of items)a.push(item)
            }
        }
        return a
    }
    property var quotesOnly: displayRows.filter(r=>!r.header)
    property int validCount: {
        let n=0
        for(let r of quotesOnly){
            let q=market.roundQuotes[r.row[1]]
            let expected=market.asiaQuoteTarget(r.row[1])
            if(q&&!q.error&&q.date&&(r.kind!=="close"||market.usQuoteReady(q))&&(!expected||q.date>=expected))n++
        }
        return n
    }
    function source(s){if(!s)return "";if(s.indexOf("Yahoo")===0)return "Yahoo";if(s.indexOf("鉅亨")===0)return "鉅亨";if(s.indexOf("FRED")===0)return "FRED";if(s.indexOf("Cboe")===0)return "Cboe";if(s.indexOf("央行")===0)return "央行";if(s.indexOf("ECB")===0)return "ECB";return s==="TWSE"?"證交所":s}

    function detailText(sym){
        let a=[market.status,market.diagnostics]
        for(let item of quotesOnly){
            let r=item.row
            if(sym&&r[1]!==sym)continue
            let q=market.quotes[r[1]]
            a.push(r[0]+" "+r[1]+"｜"+r[2]+"\n"+(q&&!q.error?q.source+"｜"+q.date+" vs "+q.prev_date+"｜昨收 "+q.previous+"｜"+market.stamp(q):"無有效行情"))
        }
        return a.join("\n\n")
    }
    component NavButton: Button {
        id: b
        property bool selected: false
        font.pixelSize: win.navSize; font.bold: false
        implicitHeight: Math.max(44, win.navSize+22)
        leftPadding: 4; rightPadding: 4
        contentItem: Text {text:b.text; color:b.enabled?"#f3f5fb":"#a89985";font:b.font; horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;fontSizeMode:Text.HorizontalFit;minimumPixelSize:15;elide:Text.ElideRight}
        background: Rectangle {radius:5; color:b.selected?"#70282c":b.down?"#5d3235":"#302023";border.color:b.selected?"#ffd269":"#927044";border.width:b.selected?2:1}
    }

    property bool exitConfirmed: false
    function askExit(){if(!exitDialog.opened)exitDialog.open()}
    onClosing: function(close) {
        if(!exitConfirmed){close.accepted=false;win.askExit()}
    }
    Shortcut {sequence:"Esc";enabled:!exitDialog.opened&&!taiwanNewsDialog.opened&&!sectorDialog.opened&&!newsDialog.opened&&!vocabDialog.opened&&!details.opened&&!widgetDialog.opened;onActivated:{if(win.visibility===Window.FullScreen)win.showNormal();else win.askExit()}}
    Shortcut {sequence:"Back";enabled:!exitDialog.opened&&!taiwanNewsDialog.opened&&!sectorDialog.opened&&!newsDialog.opened&&!vocabDialog.opened&&!details.opened&&!widgetDialog.opened;onActivated:win.askExit()}
    Connections { target: brief; function onRouteChanged(){ let r=brief.route; if(r.indexOf("article:")===0){try{let a=JSON.parse(r.slice(8));vocabDialog.close();newsDialog.open();articleReader.open(a);newsDialog.reading=true;newsDialog.settingsOpen=false;readScroll.contentItem.contentY=0}catch(e){newsDialog.open()}} else if(r==="news"||r==="article")newsDialog.open(); else if(r==="vocab")vocabDialog.open(); else if(r==="market"||r==="refresh"){newsDialog.close();vocabDialog.close();} if(r)brief.clearRoute() } }
    ColumnLayout {
        anchors.fill:parent;anchors.margins:5;anchors.topMargin:Qt.platform.os==="android"&&win.visibility!==Window.FullScreen?30:5;spacing:3
        RowLayout {Layout.fillWidth:true; spacing:3
            NavButton{text:"行情";selected:true;Layout.fillWidth:true;onClicked:{newsDialog.close();vocabDialog.close()}}
            NavButton{text:"產業連動";Layout.fillWidth:true;onClicked:win.openSector()}
            NavButton{text:"英文新聞";Layout.fillWidth:true;onClicked:newsDialog.open()}
            NavButton{text:"台股新聞";Layout.fillWidth:true;onClicked:win.openTaiwanNews()}
            NavButton{text:"單字／收藏";Layout.fillWidth:true;onClicked:vocabDialog.open()}
        }
        Rectangle {Layout.fillWidth:true;Layout.preferredHeight:Math.max(40,win.base+14);color:"#49252a";radius:4
            RowLayout {anchors.fill:parent;anchors.margins:5
                Text {Layout.fillWidth:true;text:"全球行情｜"+win.quotesOnly.length+" 項";color:"white";font.pixelSize:win.base;elide:Text.ElideRight}
                Text {text:win.versionLabel;color:"#eac58b";font.pixelSize:12}
                NavButton{text:"Widget";visible:Qt.platform.os==="android";Layout.preferredWidth:76;font.pixelSize:15;onClicked:widgetDialog.open()}
            }
        }
        Text {Layout.fillWidth:true;text:(win.core.trading?"美股盤中｜":"美股交易日｜")+(win.core.date||"待更新");color:"#dfc39c";font.pixelSize:win.small}
        Rectangle {Layout.fillWidth:true;Layout.preferredHeight:Math.max(33,win.small+15);color:"#261b1c";radius:4
            Text {anchors.fill:parent;anchors.margins:3;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;fontSizeMode:Text.HorizontalFit;minimumPixelSize:13;text:win.core.valid?(win.core.provisional?"核心參考 ":"核心 ")+win.core.direction+"  "+market.format(win.core.score,2,true)+"%｜"+win.core.weight+"% 權重":(market.busy?"核心資料更新中":("核心行情待核｜"+(win.core.date||"交易日曆待更新")+"｜"+win.core.weight+"%"));color:win.core.valid?(win.core.score>0?"#f5a4a9":win.core.score<0?"#22dc83":"#ffd269"):"#b8a48b";font.bold:true;font.pixelSize:win.small}
        }

        Rectangle {Layout.fillWidth:true;Layout.preferredHeight:Math.max(30,win.small+12);color:"#49252a"
            Row {anchors.fill:parent;Repeater{model:["名稱／代號","收盤／報價","漲跌幅／金額"];delegate:Text{required property var modelData;width:parent.width/3;height:parent.height;text:modelData;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;color:"#eac58b";font.bold:true;font.pixelSize:win.small}}}
        }

        ListView {
            id:board;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:win.displayRows;boundsBehavior:Flickable.StopAtBounds;reuseItems:true;flickableDirection:Flickable.VerticalFlick
            ScrollBar.vertical:ScrollBar{policy:ScrollBar.AsNeeded;width:10}
            delegate: Rectangle {
                id:rowItem;required property var modelData;required property int index
                width:board.width;height:modelData.header?Math.max(38,win.small+17):Math.max(80,win.base*2.9+14)
                color:modelData.header?"#49252a":index%2?"#261b1c":"#171314"
                property string sym:modelData.row[1]
                property var q:market.quotes[sym]||({})
                property var fresh:market.roundQuotes[sym]||({})
                property bool valid:!!q.date&&!q.error&&(modelData.kind!=="close"||market.usQuoteReady(q))
                property string asiaTarget:market.asiaQuoteTarget(sym)
                property bool asiaPending:valid&&asiaTarget!==""&&q.date<asiaTarget
                property int digits:sym.endsWith("=X")?4:sym==="HG=F"?3:2
                property color trend:valid?(q.pct>0?"#f5a4a9":q.pct<0?"#22dc83":"#f3f5fb"):"#b8a48b"
                property string shortDate:valid?(modelData.kind==="close"?(q.market_ts?market.stamp(q)+" 報價":q.date.slice(5)+(q.close_unconfirmed?" 參考":" 收盤"))+(market.usQuoteReady(q)?"":" 待核"):(q.market_ts?market.stamp(q)+(q.reference?" 報價":""):q.date.slice(5)+(q.reference?" 參考":q.daily_close?" 收盤":" 日線"))+(asiaPending?" 待核":"")):""
                Text {visible:rowItem.modelData.header;anchors.fill:parent;anchors.leftMargin:9;verticalAlignment:Text.AlignVCenter;text:rowItem.modelData.header?rowItem.modelData.row[0]+"  ("+rowItem.modelData.count+")":"";color:"#ffd269";font.bold:true;font.pixelSize:win.small+3;elide:Text.ElideRight}
                RowLayout {visible:!rowItem.modelData.header;anchors.fill:parent;anchors.margins:5;spacing:6
                    Column {Layout.fillWidth:true;Layout.preferredWidth:1;spacing:2
                        Text {width:parent.width;text:rowItem.modelData.row[0];color:"#f3f5fb";font.pixelSize:win.base;font.bold:true;wrapMode:Text.WrapAtWordBoundaryOrAnywhere;maximumLineCount:2;elide:Text.ElideRight}
                        Text {width:parent.width;text:rowItem.sym;color:"#b8a48b";font.pixelSize:win.small;elide:Text.ElideRight}
                    }
                    Column {Layout.fillWidth:true;Layout.preferredWidth:1;spacing:2
                        Text {width:parent.width;text:rowItem.valid?market.format(rowItem.q.price,rowItem.digits,false):"--";color:rowItem.valid?"#f3f5fb":"#b8a48b";font.bold:true;font.pixelSize:win.base;fontSizeMode:Text.Fit;minimumPixelSize:15;horizontalAlignment:Text.AlignRight}
                        Text {width:parent.width;text:rowItem.valid?rowItem.shortDate+" "+win.source(rowItem.q.source)+(market.loaded&&(rowItem.fresh.error||rowItem.fresh.date!==rowItem.q.date||rowItem.fresh.source!==rowItem.q.source)?" 舊":""):market.busy?"讀取中":rowItem.q.error?(rowItem.sym==="DLELY"?"報價待核":"無資料"):"請按更新";color:"#b8a48b";font.pixelSize:win.small;wrapMode:Text.WrapAtWordBoundaryOrAnywhere;maximumLineCount:2;horizontalAlignment:Text.AlignRight;elide:Text.ElideRight}
                    }
                    Column {Layout.fillWidth:true;Layout.preferredWidth:1;spacing:2
                        Text {width:parent.width;text:rowItem.valid?(rowItem.q.pct>0?"▲ ":rowItem.q.pct<0?"▼ ":"")+market.format(rowItem.q.pct,2,true)+"%":rowItem.q.error?"無資料":market.busy?"…":"--";color:rowItem.trend;font.pixelSize:win.base+5;font.bold:true;fontSizeMode:Text.Fit;minimumPixelSize:15;horizontalAlignment:Text.AlignRight}
                        Text {width:parent.width;text:rowItem.valid?market.format(rowItem.q.change,rowItem.digits,rowItem.q.change!==0)+(rowItem.sym==="^TNX"?" 點":""):"";color:rowItem.trend;font.pixelSize:win.small+1;horizontalAlignment:Text.AlignRight;elide:Text.ElideRight}
                    }
                }

                TapHandler {enabled:!rowItem.modelData.header;onTapped:{details.body=win.detailText(rowItem.sym);details.open()}}
            }
        }
        Text {Layout.fillWidth:true;color:"#e7c983";font.pixelSize:win.small;text:"本輪可用 "+win.validCount+"/"+win.quotesOnly.length+"｜美亞日期檢查"}
        Text {Layout.fillWidth:true;text:market.status;color:"#dfc39c";font.pixelSize:win.small;font.bold:true;wrapMode:Text.Wrap;maximumLineCount:2;elide:Text.ElideRight}
        RowLayout {Layout.fillWidth:true;spacing:3
            NavButton{text:"驗證";enabled:market.loaded&&!market.busy;Layout.fillWidth:true;onClicked:market.verify()}
            NavButton{text:"詳情";Layout.fillWidth:true;onClicked:{details.body=win.detailText("");details.open()}}
            NavButton{text:market.busy?"更新中":"更新";enabled:!market.busy;Layout.fillWidth:true;onClicked:{market.refresh();brief.refreshNews()}}
            NavButton{text:win.visibility===Window.FullScreen?"還原":"全屏";Layout.fillWidth:true;onClicked:win.visibility===Window.FullScreen?win.showNormal():win.showFullScreen()}
            NavButton{text:"結束";Layout.fillWidth:true;onClicked:win.askExit()}
        }
    }
    Dialog {
        id:exitDialog;title:"是否結束程式？";modal:true;anchors.centerIn:parent;width:Math.min(win.width-20,440)
        standardButtons:Dialog.NoButton
        closePolicy:Popup.CloseOnEscape
        ColumnLayout {
            anchors.fill:parent;spacing:12
            Text {Layout.fillWidth:true;text:market.busy?"行情正在更新。結束後本輪未完成的資料不會保存。":"已保存的行情、關聯字典與收藏不會刪除。";color:"#eac58b";font.pixelSize:win.small;wrapMode:Text.Wrap}
            RowLayout {
                Layout.fillWidth:true
                NavButton{text:"取消";Layout.fillWidth:true;onClicked:exitDialog.close()}
                NavButton{text:"確定結束";selected:true;Layout.fillWidth:true;onClicked:{win.exitConfirmed=true;exitDialog.close();Qt.quit()}}
            }
        }
    }
    Dialog {
        id:sectorDialog;title:Qt.platform.os==="android"?"":"UsMorningBrief PC｜台股產業連動";modal:true
        anchors.centerIn:parent;width:win.width-8;height:win.height-(Qt.platform.os==="android"?60:20);standardButtons:Qt.platform.os==="android"?Dialog.NoButton:Dialog.Close
        Loader {id:sectorLoader;anchors.fill:parent;active:sectorDialog.opened&&!!sectorLink
            sourceComponent: Qt.platform.os==="android" || win.width<780 ? mobileSectorComponent : desktopSectorComponent
        }
    }
    Component {id:mobileSectorComponent; MobileSectorLink {backend:sectorLink;marketBackend:market;onReturnRequested:sectorDialog.close()}}
    Component {id:desktopSectorComponent; SectorLink {backend:sectorLink;marketBackend:market}}
    Dialog{
      id:taiwanNewsDialog;title:"";modal:true;anchors.centerIn:parent;width:win.width-8;height:win.height-60;standardButtons:Dialog.NoButton
      onOpened:{if(taiwanNews.items.length===0&&!taiwanNews.busy&&Qt.application.arguments.indexOf("--tw-news-ui-smoke")<0)taiwanNews.refresh()}
      onClosed:taiwanNews.closeArticle()
      Loader{id:twNewsLoader;anchors.fill:parent;active:taiwanNewsDialog.opened;sourceComponent:Component{TaiwanNewsView{backend:taiwanNews;onReturnRequested:taiwanNewsDialog.close()}}}
    }
    Dialog {id:details;property string body:"";title:"行情資料詳情";modal:true;anchors.centerIn:parent;width:Math.min(win.width-20,680);height:Math.min(win.height-20,560);standardButtons:Dialog.Close
        ColumnLayout{anchors.fill:parent;RowLayout{Layout.fillWidth:true;NavButton{text:"全"+win.quotesOnly.length+"筆報表";Layout.fillWidth:true;onClicked:details.body=market.auditReport()} NavButton{text:"複製報表";Layout.fillWidth:true;onClicked:{market.copyAudit();details.body=market.auditReport()}}}ScrollView{Layout.fillWidth:true;Layout.fillHeight:true;TextArea{text:details.body;readOnly:true;wrapMode:TextEdit.Wrap;font.pixelSize:win.base;selectByMouse:true}}}
    }


 Dialog{id:newsDialog;title:"";modal:true;anchors.centerIn:parent;width:win.width-6;height:win.height-50;standardButtons:Dialog.NoButton
  property bool reading:false
  property bool settingsOpen:false
  onOpened:{reading=false;settingsOpen=false;if(brief.news.length===0&&!brief.newsBusy)brief.refreshNews()}
  ColumnLayout{anchors.fill:parent;spacing:4
   RowLayout{Layout.fillWidth:true;spacing:3
    NavButton{text:newsDialog.reading?"‹ 返回":"關閉";Layout.preferredWidth:104;Layout.minimumHeight:48;font.bold:true;selected:newsDialog.reading;onClicked:{if(newsDialog.reading){articleReader.cancel();newsDialog.reading=false;newsDialog.settingsOpen=false}else newsDialog.close()}}
    Text{Layout.fillWidth:true;text:newsDialog.reading?"新聞精讀":"焦點新聞";color:"#eac58b";font.pixelSize:win.base;elide:Text.ElideRight}
    Text{text:win.versionLabel;color:"#b8a48b";font.pixelSize:12}
    NavButton{text:newsDialog.reading?"⚙":brief.newsBusy?"…":"更新";Layout.preferredWidth:68;enabled:newsDialog.reading||!brief.newsBusy;onClicked:{if(newsDialog.reading)newsDialog.settingsOpen=!newsDialog.settingsOpen;else brief.refreshNews()}}
   }
   StackLayout{Layout.fillWidth:true;Layout.fillHeight:true;currentIndex:newsDialog.reading?1:0
    ColumnLayout{spacing:3
     Text{Layout.fillWidth:true;text:brief.status;color:"#b99560";wrapMode:Text.Wrap;font.pixelSize:win.small}
     ListView{id:newsList;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:brief.news;reuseItems:true;boundsBehavior:Flickable.StopAtBounds
      delegate:Rectangle{required property var modelData;width:newsList.width;height:newsCol.implicitHeight+14;color:"#211b20"
       Column{id:newsCol;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.margins:7;spacing:3
        Text{width:parent.width;text:modelData.links+"  "+modelData.score+" 分";color:"#eac58b";font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
        Text{width:parent.width;text:modelData.title;color:"#f6e6d7";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText}
        Text{width:parent.width;text:modelData.source+"｜"+modelData.published;color:"#b8a48b";font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       }
       TapHandler{onTapped:{if(articleReader.busy)return;articleReader.open(modelData);newsDialog.reading=true;newsDialog.settingsOpen=false;readScroll.contentItem.contentY=0}}
      }
     }
    }
    ColumnLayout{spacing:4
     RowLayout{Layout.fillWidth:true;spacing:3
      NavButton{text:"原文";Layout.fillWidth:true;enabled:!articleReader.busy;onClicked:articleReader.reload()}
      NavButton{text:articleReader.analyzed?"已精讀":"AI 精讀";Layout.fillWidth:true;enabled:articleReader.ready&&!articleReader.busy&&!articleReader.analyzed;onClicked:{if(articleReader.keyConfigured)articleReader.analyze();else newsDialog.settingsOpen=true}}
      NavButton{text:"原網頁";Layout.fillWidth:true;onClicked:brief.openUrl(articleReader.url)}
      NavButton{text:"收藏";Layout.fillWidth:true;enabled:articleReader.ready&&!articleReader.busy;onClicked:memoryDb.saveArticle(articleReader.snapshot(),{})}
     }
     ColumnLayout{visible:newsDialog.settingsOpen;Layout.fillWidth:true
      Text{Layout.fillWidth:true;text:articleReader.keyStatus;color:"#f3d092";font.pixelSize:win.small;wrapMode:Text.Wrap}
      TextField{id:keyEdit;Layout.fillWidth:true;placeholderText:articleReader.keySaved?"Key 已保存（留空不改）":"DeepSeek API Key";echoMode:TextInput.Password;inputMethodHints:Qt.ImhHiddenText|Qt.ImhNoPredictiveText}
      RowLayout{Layout.fillWidth:true
       TextField{id:modelEdit;Layout.fillWidth:true;text:articleReader.model;placeholderText:"模型"}
       NavButton{text:"保存";onClicked:{if(articleReader.configure(keyEdit.text,modelEdit.text)){keyEdit.clear();newsDialog.settingsOpen=false}}}
      }
       Text{Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#b8a48b";font.pixelSize:12;text:memoryDb.status+(memoryDb.autoSaveStatus.length?"\n"+memoryDb.autoSaveStatus:"")}
       RowLayout{Layout.fillWidth:true
        NavButton{Layout.fillWidth:true;text:memoryDb.ready?"重讀 SQLite":"載入 SQLite";onClicked:memoryDb.reload()}
        NavButton{visible:!memoryDb.permission;Layout.fillWidth:true;text:"儲存權限";onClicked:memoryDb.grant()}
       }
     }
     Text{Layout.fillWidth:true;color:"#b99560";text:articleReader.status;font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
     Text{visible:!newsDialog.settingsOpen;Layout.fillWidth:true;text:(memoryDb.ready?"SQLite 已載入":"SQLite 未載入")+(articleReader.analyzed&&memoryDb.autoSaveStatus.length>0?"｜"+memoryDb.autoSaveStatus:"");color:"#b8a48b";font.pixelSize:12;maximumLineCount:1;elide:Text.ElideRight;TapHandler{onTapped:newsDialog.settingsOpen=true}}
     ScrollView{id:readScroll;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
      Column{width:readScroll.availableWidth;spacing:8
       Text{width:parent.width;text:articleReader.title;color:"#f3d092";font.pixelSize:win.base+2;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       Text{visible:text.length>0;width:parent.width;text:articleReader.headlineZh;color:"#e9b6b6";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       Text{width:parent.width;text:articleReader.source;color:"#b8a48b";font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       Text{visible:text.length>0;width:parent.width;text:articleReader.summary;color:"#eac58b";font.pixelSize:win.small+2;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       Repeater{model:articleReader.paragraphs
        delegate:Column{required property var modelData;width:parent.width;spacing:4
         Rectangle{width:parent.width;height:1;color:"#614a35"}
         Text{width:parent.width;text:modelData.en;color:"#f6e6d7";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText;TapHandler{onTapped:brief.speak(modelData.en)}}
         Text{visible:text.length>0;width:parent.width;text:modelData.zh;color:"#e9b6b6";font.pixelSize:win.base-2;wrapMode:Text.Wrap;textFormat:Text.PlainText}
        }
       }
       Rectangle{visible:articleReader.vocabulary.length>0;width:parent.width;height:visible?42:0;radius:5;color:"#70282c";border.color:"#e1b66d";border.width:1
        Text{anchors.centerIn:parent;text:"財經單字｜"+articleReader.vocabulary.length+" 字";color:"#ffe1a4";font.pixelSize:win.base;font.bold:true}
       }
       Repeater{model:articleReader.vocabulary
        delegate:Rectangle{required property var modelData;width:parent.width;height:wordContent.implicitHeight+18;radius:6;color:"#412126";border.color:"#bc9158";border.width:1
         Column{id:wordContent;anchors.top:parent.top;anchors.left:parent.left;anchors.right:parent.right;anchors.margins:9;spacing:4
          Text{width:parent.width;text:modelData.word;color:"#ffda95";font.pixelSize:win.base+6;font.bold:true;wrapMode:Text.Wrap;textFormat:Text.PlainText;TapHandler{onTapped:brief.speak(modelData.word)}}
          Text{width:parent.width;text:(modelData.kk?"["+modelData.kk+"]  ":"")+modelData.zh;color:"#ffd0d0";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText}
          Text{width:parent.width;text:modelData.example_en;color:"#f6e6d7";font.pixelSize:win.small+2;wrapMode:Text.Wrap;textFormat:Text.PlainText;TapHandler{onTapped:brief.speak(modelData.example_en)}}
          Text{visible:text.length>0;width:parent.width;text:modelData.example_zh;color:"#efbcb8";font.pixelSize:win.small+1;wrapMode:Text.Wrap;textFormat:Text.PlainText}
         }
        }
       }
      }
     }
    }
   }
  }
 }

 Dialog{id:widgetDialog;title:"桌面 Widget 設定";modal:true;anchors.centerIn:parent;width:win.width-16;height:Math.min(win.height-50,340);standardButtons:Dialog.Close
  property string notice:""
  onOpened:{notice=brief.widgetInfo()}
  ColumnLayout{anchors.fill:parent;spacing:6
   Text{Layout.fillWidth:true;wrapMode:Text.Wrap;text:widgetDialog.notice;color:"#eac58b";font.pixelSize:win.small}
   NavButton{text:"新增行情 Widget";Layout.fillWidth:true;onClicked:widgetDialog.notice=brief.pinWidget("market")}
   NavButton{text:"新增財經單字 Widget";Layout.fillWidth:true;onClicked:widgetDialog.notice=brief.pinWidget("vocab")}
   NavButton{text:"同步桌面單字";Layout.fillWidth:true;onClicked:{if(memoryDb.ready)memoryDb.refresh();brief.syncWidgets();widgetDialog.notice="已送出本地同步｜不呼叫 AI"}}
   NavButton{text:"檢查桌面設定";Layout.fillWidth:true;onClicked:widgetDialog.notice=brief.widgetInfo()}
   Text{Layout.fillWidth:true;wrapMode:Text.Wrap;text:"桌面新增須確認一次；行情手動更新，單字本地同步。";font.pixelSize:12;color:"#b8a48b"}
  }
 }
 Dialog{id:vocabDialog;title:"單字與收藏";modal:true;anchors.centerIn:parent;width:win.width-10;height:win.height-65;standardButtons:Dialog.Close
  property bool showArticles:false
  onOpened:{if(memoryDb.ready)memoryDb.refresh()}
  ColumnLayout{anchors.fill:parent;spacing:4
   RowLayout{Layout.fillWidth:true
    Text{Layout.fillWidth:true;wrapMode:Text.Wrap;color:"#b8a48b";text:(memoryDb.ready?"SQLite 已載入":"SQLite 未載入")+"｜"+memoryDb.articles.length+" 篇"+(memoryDb.pendingCount?"｜待補存 "+memoryDb.pendingCount+" 篇":"");font.pixelSize:12}
    Text{text:win.versionLabel;color:"#b8a48b";font.pixelSize:12}
   }
    RowLayout{Layout.fillWidth:true;visible:!memoryDb.ready
     NavButton{text:"載入 SQLite";Layout.fillWidth:true;onClicked:memoryDb.reload()}
     NavButton{text:"儲存權限";visible:!memoryDb.permission;Layout.fillWidth:true;onClicked:memoryDb.grant()}
    }
   RowLayout{Layout.fillWidth:true
     NavButton{text:"單字 "+brief.vocab.length;selected:!vocabDialog.showArticles;Layout.fillWidth:true;onClicked:vocabDialog.showArticles=false}
    NavButton{text:"收藏 "+memoryDb.articles.length;selected:vocabDialog.showArticles;Layout.fillWidth:true;onClicked:vocabDialog.showArticles=true}
    NavButton{text:"重讀";Layout.preferredWidth:76;onClicked:memoryDb.reload()}
   }
   StackLayout{Layout.fillWidth:true;Layout.fillHeight:true;currentIndex:vocabDialog.showArticles?1:0
    ListView{id:vocabList;clip:true;model:brief.vocab
     delegate:Rectangle{required property var modelData;width:vocabList.width;height:Math.max(70,wordCol.implicitHeight+10);color:"#211b20"
      RowLayout{anchors.fill:parent;anchors.margins:4
       Column{id:wordCol;Layout.fillWidth:true
        Text{width:parent.width;text:modelData.word||"";color:"#f3d092";font.pixelSize:win.base+6;wrapMode:Text.Wrap;textFormat:Text.PlainText}
        Text{width:parent.width;text:modelData.kk||"";color:"#bfb0e9";font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       }
       Text{Layout.preferredWidth:parent.width*.38;text:modelData.zh||"";color:"#e9b6b6";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText}
      }
      TapHandler{onTapped:brief.speak(modelData.word||"")}
     }
    }
    ListView{id:savedList;clip:true;model:memoryDb.articles
     Text{anchors.centerIn:parent;visible:savedList.count===0;text:"尚無收藏文章";font.pixelSize:win.base;color:"#b8a48b"}
     delegate:Rectangle{required property var modelData;width:savedList.width;height:articleCol.implicitHeight+14;color:"#211b20"
      Column{id:articleCol;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.margins:7
       Text{width:parent.width;text:modelData.title||"";color:"#f3d092";font.pixelSize:win.base;wrapMode:Text.Wrap;textFormat:Text.PlainText}
       Text{width:parent.width;text:(modelData.pending?"待補存｜":"已存｜")+(modelData.source||"")+"｜"+(modelData.created_at||"");color:"#b8a48b";font.pixelSize:win.small;wrapMode:Text.Wrap;textFormat:Text.PlainText}
      }
      TapHandler{onTapped:{let a=memoryDb.loadArticle(modelData.id);if(!a.title)return;articleReader.restore(a);vocabDialog.close();newsDialog.open();newsDialog.reading=true}}
     }
    }
   }
  }
 }
}
