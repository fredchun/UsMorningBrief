import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id: root
 required property var backend
 required property var marketBackend
 property string selectedId: ""
 property var current: {
     const a=backend.sectors
     for(let r of a)if(r.id===selectedId)return r
     return a.length?a[0]:({})
 }
 property var hist: {let date=backend.selectedDate;let rows=backend.sectors;return current.id?backend.history(current.id):[]}
 function pct(v){return Number(v)>0?"+"+Number(v).toFixed(2)+"%":Number(v).toFixed(2)+"%"}
 function trend(v){return Number(v)>0?"#ef8086":Number(v)<0?"#22dc83":"#e5d7bf"}
 function editGroup(fresh){editor.editId=fresh?"":current.id;groupName.text=fresh?"":current.name;us.text=fresh?"":current.us;tw.text=fresh?"":current.tw;editor.open()}
 ColumnLayout {
  anchors.fill:parent;spacing:6
  RowLayout {
   Layout.fillWidth:true
   Text {text:"產業連動｜Cross-Market Linkage";color:"#eac58b";font.pixelSize:25;font.bold:true;Layout.fillWidth:true}
   ComboBox {id:dateBox;Layout.preferredWidth:160;model:backend.dates;currentIndex:backend.dates.indexOf(backend.selectedDate);onActivated:index=>backend.selectDate(backend.dates[index])}
   Button {text:marketBackend.busy?"更新中…":"更新行情";enabled:!marketBackend.busy;onClicked:marketBackend.refresh()}
   Button {text:"新增板塊";enabled:backend.ready;onClicked:root.editGroup(true)}
  }
  Text {Layout.fillWidth:true;text:backend.status;color:"#d4b78d";font.pixelSize:14;wrapMode:Text.Wrap}
  Text {Layout.fillWidth:true;text:"等權平均＝有效美股成員漲跌幅總和 ÷ 有效成員數｜覆蓋率至少70%，且至少2檔（單檔集合除外）｜參考收盤明確標記";color:"#b8a48b";font.pixelSize:13;wrapMode:Text.Wrap}
  RowLayout {
   Layout.fillWidth:true;Layout.fillHeight:true;spacing:8
   Rectangle {
    Layout.preferredWidth:360;Layout.minimumWidth:250;Layout.fillHeight:true;color:"#1c171b";radius:5;border.color:"#654a36"
    ListView {
     id: sectorsList;anchors.fill:parent;anchors.margins:4;clip:true;spacing:3;model:backend.sectors
     ScrollBar.vertical:ScrollBar{}
     delegate:Rectangle {
      required property var modelData
      width:sectorsList.width;height:68;radius:4;color:root.current.id===modelData.id?"#49252a":"#272023";border.color:root.current.id===modelData.id?"#d9b36e":"#39292a";border.width:root.current.id===modelData.id?2:1
      RowLayout {
       anchors.fill:parent;anchors.margins:8
       ColumnLayout {
        Layout.fillWidth:true
        Text {Layout.fillWidth:true;text:modelData.name;color:"#f2ddbd";font.pixelSize:18;font.bold:true;elide:Text.ElideRight}
        Text {Layout.fillWidth:true;text:modelData.count+"/"+modelData.total+" 有效"+(modelData.reference?"｜參考 "+modelData.reference:"");color:"#b8a48b";font.pixelSize:13}
       }
       Text {text:modelData.valid?root.pct(modelData.score):"待資料";color:modelData.valid?root.trend(modelData.score):"#a89985";font.bold:true;font.pixelSize:22}
      }
      TapHandler {onTapped:root.selectedId=modelData.id}
     }
    }
   }
   ColumnLayout {
    Layout.fillWidth:true;Layout.fillHeight:true;spacing:5
    RowLayout {
     Layout.fillWidth:true
     Text {Layout.fillWidth:true;text:root.current.name||"尚無板塊";color:"#eac58b";font.pixelSize:24;font.bold:true}
     Button {text:"編輯關聯";enabled:!!root.current.id;onClicked:root.editGroup(false)}
     Button {text:"刪除關聯";enabled:!!root.current.id;onClicked:removeConfirm.open()}
    }
    Text {Layout.fillWidth:true;text:"美股觀察標的｜收盤或標記參考值";color:"#d9b36e";font.pixelSize:15;font.bold:true}
    Rectangle {
     Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:100;color:"#1c171b";radius:4
     ListView {
      id: quoteList;anchors.fill:parent;anchors.margins:3;clip:true;model:root.current.members||[]
      ScrollBar.vertical:ScrollBar{}
      delegate:Rectangle {
       required property var modelData
       width:quoteList.width;height:47;color:"#272023"
       RowLayout {
        anchors.fill:parent;anchors.margins:6;spacing:8
        Text {Layout.preferredWidth:72;text:modelData.symbol;color:"#eac58b";font.bold:true;font.pixelSize:16}
        Text {Layout.fillWidth:true;text:modelData.name;color:"#f3e7da";font.pixelSize:15;elide:Text.ElideRight}
        Text {Layout.preferredWidth:175;text:modelData.valid?(modelData.date+" "+(modelData.reference?"參考 ":"")+modelData.source):"缺值／日期未核";color:"#b8a48b";font.pixelSize:12;elide:Text.ElideRight}
        Text {Layout.preferredWidth:100;text:modelData.valid?root.pct(modelData.pct):"—";color:modelData.valid?root.trend(modelData.pct):"#b8a48b";font.bold:true;font.pixelSize:18;horizontalAlignment:Text.AlignRight}
       }
      }
     }
    }
    Text {text:"台股產業對應（觀察名單，非已驗證連動）";color:"#d9b36e";font.pixelSize:15;font.bold:true}
    Text {Layout.fillWidth:true;text:(root.current.tw||"—").split(",").join("　");color:"#f3e7da";font.pixelSize:17;wrapMode:Text.Wrap}
    Text {Layout.fillWidth:true;text:"歷史等權漲跌幅｜最近30個已保存美股交易日｜以目前關聯名單回算";color:"#d9b36e";font.pixelSize:14}
    Rectangle {
     Layout.fillWidth:true;Layout.preferredHeight:155;color:"#1c171b";radius:5
     Canvas {
      id: chart;anchors.fill:parent;anchors.margins:8
      property var series:root.hist
      onSeriesChanged:requestPaint()
      onWidthChanged:requestPaint()
      onHeightChanged:requestPaint()
      onPaint:{
       let ctx=getContext("2d");ctx.clearRect(0,0,width,height)
       const data=series||[], n=data.length
       const valid=data.filter(r=>r.valid)
       ctx.font="12px sans-serif";ctx.fillStyle="#b8a48b"
       if(!valid.length){ctx.fillText("尚無有效歷史；每日手動更新後累積。",12,30);return}
       let max=1;for(let r of valid)max=Math.max(max,Math.abs(Number(r.score)))
       const left=48, bottom=height-23, top=12, half=(bottom-top)/2, zero=top+half, step=(width-left-8)/Math.max(1,n)
       ctx.strokeStyle="#716253";ctx.beginPath();ctx.moveTo(left,zero);ctx.lineTo(width-4,zero);ctx.stroke()
       ctx.fillText("+"+max.toFixed(1)+"%",0,top+8);ctx.fillText("0",20,zero+4);ctx.fillText("-"+max.toFixed(1)+"%",0,bottom)
       for(let i=0;i<n;i++){let r=data[i];if(!r.valid)continue;let v=Number(r.score),h=v/max*half,x=left+i*step+step*.12;ctx.fillStyle=v>=0?"#df6876":"#22a970";if(r.reference)ctx.globalAlpha=.55;ctx.fillRect(x,h>=0?zero-h:zero,Math.max(2,step*.76),Math.max(1,Math.abs(h)));ctx.globalAlpha=1}
       ctx.fillStyle="#b8a48b";ctx.fillText(data[0].date.slice(5),left,bottom+17);ctx.textAlign="right";ctx.fillText(data[n-1].date.slice(5),width-5,bottom+17);ctx.textAlign="left"
      }
     }
    }
    Text {Layout.fillWidth:true;text:"淡色柱含參考值；缺資料留空，不補零。台股名單僅供對照，未另外擷取個股即時行情。";font.pixelSize:12;color:"#b8a48b";wrapMode:Text.Wrap}
   }
  }
  Text {Layout.fillWidth:true;text:"PC SQLite："+backend.databasePath;color:"#a38f7c";font.pixelSize:11;elide:Text.ElideMiddle}
 }
 Dialog {
  id: editor;property string editId:"";title:"編輯產業關聯";modal:true;anchors.centerIn:parent;width:Math.min(root.width-30,700);standardButtons:Dialog.NoButton
  ColumnLayout {
   anchors.fill:parent
   Label {text:"板塊名稱"}
   TextField {id:groupName;Layout.fillWidth:true;placeholderText:"例如 光通訊"}
   Label {text:"國際標的（以逗號分隔，限既有美股行情代號）"}
   TextArea {id:us;Layout.fillWidth:true;Layout.preferredHeight:80;wrapMode:TextEdit.Wrap}
   Label {Layout.fillWidth:true;text:"可用："+backend.availableSymbols.join("、");wrapMode:Text.Wrap;font.pixelSize:12}
   Label {text:"台股觀察名單（代號＋名稱，以逗號分隔）"}
   TextArea {id:tw;Layout.fillWidth:true;Layout.preferredHeight:95;wrapMode:TextEdit.Wrap}
   Label {Layout.fillWidth:true;text:backend.status;wrapMode:Text.Wrap;color:"#eac58b"}
   RowLayout {Layout.fillWidth:true;Item{Layout.fillWidth:true} Button{text:"取消";onClicked:editor.close()} Button{text:"儲存";onClicked:{if(backend.saveGroup(editor.editId,groupName.text,us.text,tw.text))editor.close()}}}
  }
 }
 Dialog {id:removeConfirm;title:"刪除這組產業關聯？歷史行情不會刪除。";modal:true;anchors.centerIn:parent;standardButtons:Dialog.Yes|Dialog.No;onAccepted:{backend.removeGroup(root.current.id);root.selectedId=""}}
}
