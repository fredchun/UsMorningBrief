import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Item{
 id:root
 required property var backend
 signal returnRequested()
 property int filter:1
 property real base:Math.max(22,Math.min(30,width/16))
 property var filtered:{let rows=backend.items;return rows.filter(r=>r.source===(filter===1?"鉅亨":"非凡"))}
 property var readingRows:[]
 property int readingIndex:-1
 function openAt(i){
  if(i<0||i>=readingRows.length)return
  readingIndex=i
  backend.open(readingRows[i])
  if(articleScroll.contentItem)articleScroll.contentItem.contentY=0
 }
 function goBack(){if(backend.reading){backend.closeArticle();readingRows=[];readingIndex=-1}else returnRequested()}
 component NewsButton:Button{
  id:b
  property bool selected:false
  font.pixelSize:root.base-2;implicitHeight:49
  contentItem:Text{text:b.text;color:b.enabled?"#f3e7da":"#aa9680";font:b.font;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;fontSizeMode:Text.HorizontalFit;minimumPixelSize:17;elide:Text.ElideRight}
  background:Rectangle{radius:4;color:b.selected||b.down?"#70282c":"#302023";border.color:b.selected?"#eac58b":"#927044";border.width:b.selected?2:1}
 }
 ColumnLayout{
  anchors.fill:parent;spacing:5
  RowLayout{
   Layout.fillWidth:true
   NewsButton{text:"‹ 返回";Layout.preferredWidth:85;onClicked:root.goBack()}
   Text{Layout.fillWidth:true;text:backend.reading?"中文新聞":"台股新聞";color:"#eac58b";font.pixelSize:root.base+3;font.weight:Font.Normal}
   NewsButton{text:backend.reading?"重讀":backend.busy?"更新中":"更新";enabled:backend.reading?!backend.articleBusy:!backend.busy;Layout.preferredWidth:84;onClicked:backend.reading?backend.retry():backend.refresh()}
  }
  RowLayout{
   visible:!backend.reading;Layout.fillWidth:true
   NewsButton{text:"鉅亨";selected:root.filter===1;Layout.fillWidth:true;onClicked:root.filter=1}
   NewsButton{text:"非凡";selected:root.filter===2;Layout.fillWidth:true;onClicked:root.filter=2}
  }
  RowLayout{
   Layout.fillWidth:true;visible:!backend.reading
   Text{Layout.fillWidth:true;text:backend.status;color:"#d4b78d";font.pixelSize:root.base-5;wrapMode:Text.Wrap}
  }
  StackLayout{
   Layout.fillWidth:true;Layout.fillHeight:true;currentIndex:backend.reading?1:0
   ListView{
    id:newsList;clip:true;spacing:4;model:root.filtered;boundsBehavior:Flickable.StopAtBounds
    ScrollBar.vertical:ScrollBar{}
    delegate:Rectangle{
     required property var modelData
     required property int index
     width:newsList.width;height:headline.implicitHeight+16;color:"#211b20";radius:4;border.color:"#594034"
     Column{
      id:headline;width:parent.width-16;x:8;y:8;spacing:4
      Text{width:parent.width;text:modelData.source+"｜"+modelData.timeText+(modelData.category?"｜"+modelData.category:"");color:"#d4b78d";font.pixelSize:root.base-5;wrapMode:Text.Wrap;textFormat:Text.PlainText}
      Text{width:parent.width;text:modelData.title;color:"#f6e6d7";font.pixelSize:root.base;font.weight:Font.Normal;wrapMode:Text.Wrap;textFormat:Text.PlainText}
     }
     TapHandler{onTapped:{root.readingRows=root.filtered.slice();root.openAt(index)}}
    }
    Text{anchors.centerIn:parent;visible:newsList.count===0;text:backend.busy?"新聞更新中…":"暫無新聞，請按更新";color:"#d4b78d";font.pixelSize:root.base}
   }
   ColumnLayout{
    spacing:5
    RowLayout{
     Layout.fillWidth:true
     NewsButton{text:"原網頁 ↗";Layout.fillWidth:true;onClicked:backend.openExternal()}
    }
    Text{Layout.fillWidth:true;text:backend.articleStatus;color:"#d4b78d";font.pixelSize:root.base-5;wrapMode:Text.Wrap}
    ScrollView{
     id:articleScroll;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
     Column{
      width:articleScroll.availableWidth;spacing:10
      Text{width:parent.width;text:backend.title;color:"#f5d9a0";font.pixelSize:root.base+4;font.weight:Font.Normal;wrapMode:Text.Wrap;textFormat:Text.PlainText}
      Text{width:parent.width;text:backend.source+"｜"+backend.published;color:"#c6b69e";font.pixelSize:root.base-4;wrapMode:Text.Wrap}
      Repeater{model:backend.paragraphs;delegate:Text{required property var modelData;width:parent.width;text:modelData;color:"#f6e6d7";font.pixelSize:root.base;wrapMode:Text.Wrap;textFormat:Text.PlainText;lineHeight:1.2}}
      Item{width:parent.width;height:64}
     }
    }
   }
  }
 }
 component ArticleArrow:Button{
  id:arrow
  width:64;height:56;padding:0
  background:Item{}
  contentItem:Text{
   text:arrow.text;color:"#f2d5a0";opacity:arrow.enabled?(arrow.down?1.0:0.72):0.22
   font.pixelSize:42;font.weight:Font.Normal
   horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter
  }
 }
 Row{
  z:20;visible:backend.reading
  anchors.right:parent.right;anchors.rightMargin:5
  anchors.bottom:parent.bottom;anchors.bottomMargin:4
  spacing:12
  ArticleArrow{text:"←";enabled:root.readingIndex>0;Accessible.name:"上一篇新聞";onClicked:root.openAt(root.readingIndex-1)}
  ArticleArrow{text:"→";enabled:root.readingIndex>=0&&root.readingIndex+1<root.readingRows.length;Accessible.name:"下一篇新聞";onClicked:root.openAt(root.readingIndex+1)}
 }
}
