import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id: root
 required property var backend
 required property var marketBackend
 signal returnRequested()
 property string selectedId:""
 property real base: Math.max(22,Math.min(30,width/16))
 property bool showHistory:false
 onSelectedIdChanged: {showHistory=false;detail.contentItem.contentY=0}
 property var current: {
   const rows=backend.sectors
   for(let r of rows)if(r.id===selectedId)return r
   return ({})
 }
 property var hist: {let date=backend.selectedDate;let rows=backend.sectors;return current.id?backend.history(current.id):[]}
 function pct(v){let n=Number(v);return (n>0?"+":"")+n.toFixed(2)+"%"}
 function trend(v){return Number(v)>0?"#ef8086":Number(v)<0?"#22dc83":"#f3e7da"}
 function twCode(label){let m=String(label).trim().match(/^([0-9]{4,6}[A-Za-z]?)(?:\s|$)/);return m?m[1].toUpperCase():""}
 function openAnue(label){let code=twCode(label);if(!code)return;let url="https://www.cnyes.com/twstock/"+code+"/summary/overview";if(!Qt.openUrlExternally(url))browserError.open()}
 function openEditor(fresh){editor.editId=fresh?"":current.id;groupName.text=fresh?"":current.name;us.text=fresh?"":current.us;tw.text=fresh?"":current.tw;editor.open()}
 component GoldButton: Button {
  id:b
  font.pixelSize:root.base
  implicitHeight:49
  contentItem:Text{text:b.text;color:b.enabled?"#f3e7da":"#a89985";font:b.font;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;elide:Text.ElideRight;fontSizeMode:Text.HorizontalFit;minimumPixelSize:19}
  background:Rectangle{radius:4;color:b.down?"#70282c":"#302023";border.color:"#927044"}
 }
 ColumnLayout{
  anchors.fill:parent;spacing:4
  RowLayout{
   Layout.fillWidth:true
   GoldButton{text:"‹ 返回";Layout.preferredWidth:87;onClicked:{if(root.selectedId)root.selectedId="";else root.returnRequested()}}
   Text{Layout.fillWidth:true;text:root.selectedId?"板塊詳情":"美股產業強弱";color:"#eac58b";font.bold:true;font.pixelSize:root.base+2;elide:Text.ElideRight}
   GoldButton{text:marketBackend.busy?"更新中":"更新";enabled:!marketBackend.busy;Layout.preferredWidth:75;onClicked:marketBackend.refresh()}
  }
  RowLayout{
   Layout.fillWidth:true
   ComboBox{Layout.fillWidth:true;model:backend.dates;currentIndex:backend.dates.indexOf(backend.selectedDate);onActivated:index=>backend.selectDate(backend.dates[index]);font.pixelSize:root.base}
   GoldButton{text:root.selectedId?"編輯":"新增";enabled:backend.ready;Layout.preferredWidth:75;onClicked:root.openEditor(!root.selectedId)}
  }
  Rectangle {
   Layout.fillWidth:true;visible:!!root.selectedId;implicitHeight:summary.implicitHeight+14;color:"#49252a";radius:5;border.color:"#d9b36e"
   Column {
    id:summary;width:parent.width-14;x:7;y:7;spacing:2
    Text{width:parent.width;text:root.current.name||"";color:"#f5d9a0";font.bold:true;font.pixelSize:root.base+2;wrapMode:Text.Wrap}
    RowLayout{
     width:parent.width
     Text{Layout.fillWidth:true;text:"美股平均"+(root.current.valid?(Number(root.current.score)>0?"上漲":Number(root.current.score)<0?"下跌":"持平"):"");color:"#f3e7da";font.pixelSize:root.base;wrapMode:Text.Wrap}
     Text{text:root.current.valid?root.pct(root.current.score):"待資料";color:root.current.valid?root.trend(root.current.score):"#b8a48b";font.bold:true;font.pixelSize:root.base+13}
    }
    Text{width:parent.width;text:(root.current.count||0)+" 檔有資料／共 "+(root.current.total||0)+" 檔"+(root.current.reference?"（含參考值）":"");color:"#f3e7da";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
   }
  }
  Text{Layout.fillWidth:true;visible:!root.selectedId;text:marketBackend.busy?"行情更新中…":backend.selectedDate?"美股收盤日："+backend.selectedDate:"請按更新取得美股行情";color:"#eac58b";font.pixelSize:root.base-2;wrapMode:Text.Wrap}
  StackLayout{
   Layout.fillWidth:true;Layout.fillHeight:true;currentIndex:root.selectedId?1:0
   ListView{
    id:groupList;clip:true;spacing:3;model:backend.sectors;boundsBehavior:Flickable.StopAtBounds
    ScrollBar.vertical:ScrollBar{policy:ScrollBar.AsNeeded}
    delegate:Rectangle{
     required property var modelData
     width:groupList.width;height:Math.max(84,groupCol.implicitHeight+14);color:"#211b20";radius:4;border.color:"#694a39"
     Column{
      id:groupCol;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.margins:7;spacing:4
      RowLayout{
       width:parent.width
       Text{Layout.fillWidth:true;text:modelData.name;color:"#eac58b";font.bold:true;font.pixelSize:root.base;wrapMode:Text.Wrap}
       Text{text:modelData.valid?root.pct(modelData.score):"待資料";color:modelData.valid?root.trend(modelData.score):"#a89985";font.bold:true;font.pixelSize:root.base+5}
      }
      Text{width:parent.width;text:"美股："+modelData.us.split(",").join(" · ");color:"#f3e7da";font.pixelSize:root.base-1;wrapMode:Text.Wrap}
      Text{width:parent.width;text:"台股："+modelData.tw.split(",").map(s=>s.replace(/^\d+\s+/,"")).join("、");color:"#d4b78d";font.pixelSize:root.base-1;wrapMode:Text.Wrap}
      Text{width:parent.width;text:modelData.count+"／"+modelData.total+" 檔有資料"+(modelData.reference?"｜含參考":"")+"　› 詳情";color:"#b8a48b";font.pixelSize:root.base-3}
     }
     TapHandler{onTapped:root.selectedId=modelData.id}
    }
   }
   ScrollView{
    id:detail;clip:true;contentWidth:availableWidth
    ColumnLayout{
     width:detail.availableWidth;spacing:6
     Text{Layout.fillWidth:true;text:"美股個別漲跌";color:"#eac58b";font.pixelSize:root.base;font.bold:true}
     Repeater{
      model:root.current.members||[]
      delegate:Rectangle{
       required property var modelData
       Layout.fillWidth:true;implicitHeight:quoteColumn.implicitHeight+12;color:"#272023";radius:3
       Column{
        id:quoteColumn;width:parent.width-12;x:6;y:6;spacing:2
        RowLayout{
         width:parent.width
         Text{Layout.fillWidth:true;text:modelData.name+" "+modelData.symbol;color:"#eac58b";font.pixelSize:root.base;font.bold:true;wrapMode:Text.Wrap}
         Text{text:modelData.valid?root.pct(modelData.pct):"—";color:modelData.valid?root.trend(modelData.pct):"#a89985";font.pixelSize:root.base+3;font.bold:true}
        }
        Text{width:parent.width;text:modelData.valid?((modelData.reference?"參考收盤":"收盤")+"｜"+modelData.source.replace("StockAnalysis日收盤","StockAnalysis")):"無有效收盤價";color:"#c6b69e";font.pixelSize:root.base-5;wrapMode:Text.Wrap}
       }
      }
     }
     Text{Layout.fillWidth:true;text:"台股相關觀察股";color:"#eac58b";font.bold:true;font.pixelSize:root.base}
     Text{Layout.fillWidth:true;text:"點股票 → 鉅亨網";color:"#d9b36e";font.pixelSize:root.base-2;wrapMode:Text.Wrap}
     GridLayout {
      Layout.fillWidth:true;columns:2;columnSpacing:5;rowSpacing:4
      Repeater {
       model:(root.current.tw||"").split(",").filter(s=>s.length>0)
       delegate:Rectangle {
        required property var modelData
        property bool linkable:root.twCode(modelData)!==""
        Layout.fillWidth:true;implicitHeight:twName.implicitHeight+14;color:twTap.pressed&&linkable?"#70282c":"#2b2023";radius:4
        border.color:linkable?"#927044":"#2b2023";border.width:1
        Text{id:twName;width:parent.width-12;x:6;y:7;text:modelData+(parent.linkable?" ↗":"");color:"#f3e7da";font.pixelSize:root.base;wrapMode:Text.Wrap}
        TapHandler{id:twTap;enabled:parent.linkable;onTapped:root.openAnue(modelData)}
       }
      }
     }
     Text{Layout.fillWidth:true;text:"這些是相關觀察股，不代表台股會跟著漲跌。";color:"#c6b69e";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
     GoldButton{Layout.fillWidth:true;enabled:root.hist.length>1;text:root.hist.length<2?"歷史圖：目前 "+root.hist.length+" 天":(root.showHistory?"收起歷史圖":"查看歷史圖（"+root.hist.length+" 天）");onClicked:root.showHistory=!root.showHistory}
     Text{Layout.fillWidth:true;visible:root.showHistory;text:"每日美股平均漲跌幅";color:"#d9b36e";font.pixelSize:root.base-2;wrapMode:Text.Wrap}
     Rectangle{
      Layout.fillWidth:true;visible:root.showHistory;Layout.preferredHeight:190;color:"#211b20";radius:4
      Canvas{
       anchors.fill:parent;anchors.margins:6
       property var series:root.hist
       onSeriesChanged:requestPaint()
       onWidthChanged:requestPaint()
       onHeightChanged:requestPaint()
       onPaint:{
        let ctx=getContext("2d");ctx.clearRect(0,0,width,height);ctx.font="12px sans-serif";ctx.fillStyle="#b8a48b"
        const data=series||[],good=data.filter(r=>r.valid),n=data.length
        if(!good.length){ctx.fillText("每日更新後累積歷史資料",10,30);return}
        let max=1;for(let r of good)max=Math.max(max,Math.abs(Number(r.score)))
        const left=42,bottom=height-22,top=12,half=(bottom-top)/2,zero=top+half,step=(width-left-5)/Math.max(1,n)
        ctx.strokeStyle="#897968";ctx.beginPath();ctx.moveTo(left,zero);ctx.lineTo(width-4,zero);ctx.stroke()
        ctx.fillText("+"+max.toFixed(1)+"%",0,top+7);ctx.fillText("0",20,zero+4);ctx.fillText("-"+max.toFixed(1)+"%",0,bottom)
        for(let i=0;i<n;i++){let r=data[i];if(!r.valid)continue;let v=Number(r.score),h=v/max*half,x=left+i*step+step*.1;ctx.fillStyle=v>=0?"#df6876":"#22a970";ctx.globalAlpha=r.reference?.55:1;ctx.fillRect(x,h>=0?zero-h:zero,Math.max(2,step*.8),Math.max(1,Math.abs(h)));ctx.globalAlpha=1}
        ctx.fillStyle="#b8a48b";ctx.fillText(data[0].date.slice(5),left,bottom+16);ctx.textAlign="right";ctx.fillText(data[n-1].date.slice(5),width-5,bottom+16);ctx.textAlign="left"
       }
      }
     }
     Text{Layout.fillWidth:true;visible:root.showHistory;text:"淡色表示含參考行情。依現有名單計算，沒有資料的日期留空。";color:"#b8a48b";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
    }
   }
  }
  GoldButton{visible:!root.selectedId;Layout.fillWidth:true;text:"這些數字怎麼看？";onClicked:helpDialog.open()}
 }
 Dialog{
  id:editor;property string editId:"";title:"產業關聯字典";modal:true;anchors.centerIn:parent;width:root.width-8;height:Math.min(root.height-8,560);standardButtons:Dialog.NoButton
  ColumnLayout{
   anchors.fill:parent
   TextField{id:groupName;Layout.fillWidth:true;placeholderText:"板塊名稱";font.pixelSize:root.base}
   Label{text:"美股代號（逗號分隔）";font.pixelSize:root.base-2}
   TextArea{id:us;Layout.fillWidth:true;Layout.preferredHeight:64;wrapMode:TextEdit.Wrap;font.pixelSize:root.base}
   Label{text:"台股代號＋名稱（逗號分隔）";font.pixelSize:root.base-2}
   TextArea{id:tw;Layout.fillWidth:true;Layout.fillHeight:true;wrapMode:TextEdit.Wrap;font.pixelSize:root.base}
   Label{Layout.fillWidth:true;text:backend.status;wrapMode:Text.Wrap;font.pixelSize:root.base-3}
   RowLayout{Layout.fillWidth:true;GoldButton{text:"取消";Layout.fillWidth:true;onClicked:editor.close()} GoldButton{text:"儲存";Layout.fillWidth:true;onClicked:{if(backend.saveGroup(editor.editId,groupName.text,us.text,tw.text))editor.close()}}}
   GoldButton{visible:!!editor.editId;Layout.fillWidth:true;text:"刪除板塊";onClicked:{editor.close();confirmDelete.open()}}
  }
 }
 Dialog{
  id:helpDialog;title:"如何閱讀產業強弱";modal:true;anchors.centerIn:parent;width:root.width-8;standardButtons:Dialog.Close
  contentItem:Text{width:root.width-40;text:"板塊漲跌：把同組有效美股的漲跌幅加起來，再除以檔數。紅色是漲，綠色是跌。\n\n至少七成成員有資料才顯示平均。台股名單只提供觀察方向，不是買賣訊號。";font.pixelSize:root.base;wrapMode:Text.Wrap;color:"#f3e7da"}
 }
 Dialog{id:browserError;title:"無法開啟外部瀏覽器";modal:true;anchors.centerIn:parent;width:root.width-8;standardButtons:Dialog.Close;contentItem:Text{text:"請確認手機已安裝瀏覽器。";color:"#f3e7da";font.pixelSize:root.base;wrapMode:Text.Wrap}}
 Dialog{id:confirmDelete;title:"刪除板塊？歷史行情保留。";modal:true;anchors.centerIn:parent;standardButtons:Dialog.Yes|Dialog.No;onAccepted:{backend.removeGroup(root.current.id);root.selectedId=""}}
}
