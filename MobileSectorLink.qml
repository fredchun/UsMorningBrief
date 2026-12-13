import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
 id: root
 required property var backend
 required property var marketBackend
 signal returnRequested()
 property string selectedId:""
 property real base: Math.max(16,Math.min(24,width/22))
 property var current: {
   const rows=backend.sectors
   for(let r of rows)if(r.id===selectedId)return r
   return ({})
 }
 property var hist: {let date=backend.selectedDate;let rows=backend.sectors;return current.id?backend.history(current.id):[]}
 function pct(v){let n=Number(v);return (n>0?"+":"")+n.toFixed(2)+"%"}
 function trend(v){return Number(v)>0?"#ef8086":Number(v)<0?"#22dc83":"#f3e7da"}
 function openEditor(fresh){editor.editId=fresh?"":current.id;groupName.text=fresh?"":current.name;us.text=fresh?"":current.us;tw.text=fresh?"":current.tw;editor.open()}
 component GoldButton: Button {
  id:b
  font.pixelSize:root.base
  implicitHeight:45
  contentItem:Text{text:b.text;color:b.enabled?"#f3e7da":"#a89985";font:b.font;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter;elide:Text.ElideRight;fontSizeMode:Text.HorizontalFit;minimumPixelSize:13}
  background:Rectangle{radius:4;color:b.down?"#70282c":"#302023";border.color:"#927044"}
 }
 ColumnLayout{
  anchors.fill:parent;spacing:4
  RowLayout{
   Layout.fillWidth:true
   GoldButton{text:root.selectedId?"‹ 板塊":"‹ 返回";Layout.preferredWidth:87;onClicked:{if(root.selectedId)root.selectedId="";else root.returnRequested()}}
   Text{Layout.fillWidth:true;text:root.selectedId?(root.current.name||"產業連動"):"Cross US Market";color:"#eac58b";font.bold:true;font.pixelSize:root.base+2;elide:Text.ElideRight}
   GoldButton{text:marketBackend.busy?"更新中":"更新";enabled:!marketBackend.busy;Layout.preferredWidth:75;onClicked:marketBackend.refresh()}
  }
  RowLayout{
   Layout.fillWidth:true
   ComboBox{Layout.fillWidth:true;model:backend.dates;currentIndex:backend.dates.indexOf(backend.selectedDate);onActivated:index=>backend.selectDate(backend.dates[index]);font.pixelSize:root.base}
   GoldButton{text:root.selectedId?"編輯":"新增";enabled:backend.ready;Layout.preferredWidth:75;onClicked:root.openEditor(!root.selectedId)}
  }
  Text{Layout.fillWidth:true;text:backend.status;color:"#d4b78d";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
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
       Text{Layout.fillWidth:true;text:modelData.name;color:"#eac58b";font.bold:true;font.pixelSize:root.base+3;elide:Text.ElideRight}
       Text{text:modelData.valid?root.pct(modelData.score):"待資料";color:modelData.valid?root.trend(modelData.score):"#a89985";font.bold:true;font.pixelSize:root.base+5}
      }
      Text{width:parent.width;text:"美股："+modelData.us.split(",").join(" · ");color:"#f3e7da";font.pixelSize:root.base-1;wrapMode:Text.Wrap}
      Text{width:parent.width;text:"台股："+modelData.tw.split(",").map(s=>s.replace(/^\d+\s+/,"")).join("、");color:"#d4b78d";font.pixelSize:root.base-1;wrapMode:Text.Wrap}
      Text{width:parent.width;text:modelData.count+"/"+modelData.total+" 有效"+(modelData.reference?"｜參考 "+modelData.reference:"")+"　› 詳情";color:"#b8a48b";font.pixelSize:root.base-3}
     }
     TapHandler{onTapped:root.selectedId=modelData.id}
    }
   }
   ScrollView{
    id:detail;clip:true;contentWidth:availableWidth
    ColumnLayout{
     width:detail.availableWidth;spacing:6
     Text{Layout.fillWidth:true;text:"等權平均 "+(root.current.valid?root.pct(root.current.score):"待資料")+"　"+(root.current.count||0)+"/"+(root.current.total||0);color:root.current.valid?root.trend(root.current.score):"#b8a48b";font.pixelSize:root.base+5;font.bold:true}
     Repeater{
      model:root.current.members||[]
      delegate:Rectangle{
       required property var modelData
       Layout.fillWidth:true;implicitHeight:quoteColumn.implicitHeight+12;color:"#272023";radius:3
       Column{
        id:quoteColumn;width:parent.width-12;x:6;y:6;spacing:2
        RowLayout{
         width:parent.width
         Text{Layout.fillWidth:true;text:modelData.symbol+" "+modelData.name;color:"#eac58b";font.pixelSize:root.base;font.bold:true;elide:Text.ElideRight}
         Text{text:modelData.valid?root.pct(modelData.pct):"—";color:modelData.valid?root.trend(modelData.pct):"#a89985";font.pixelSize:root.base+3;font.bold:true}
        }
        Text{width:parent.width;text:modelData.valid?(modelData.date+" "+(modelData.reference?"參考 ":"")+modelData.source):"缺值／日期未核";color:"#b8a48b";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
       }
      }
     }
     Text{Layout.fillWidth:true;text:"台股對應觀察名單";color:"#eac58b";font.bold:true;font.pixelSize:root.base}
     Text{Layout.fillWidth:true;text:(root.current.tw||"—").split(",").join("　");color:"#f3e7da";font.pixelSize:root.base;wrapMode:Text.Wrap}
     Text{Layout.fillWidth:true;text:"歷史等權漲跌幅｜最近30個已保存交易日";color:"#d9b36e";font.pixelSize:root.base-2;wrapMode:Text.Wrap}
     Rectangle{
      Layout.fillWidth:true;Layout.preferredHeight:170;color:"#211b20";radius:4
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
     Text{Layout.fillWidth:true;text:"淡色柱含參考值。歷史以目前關聯名單回算；缺值不補零，並非預測。台股關聯尚未經統計驗證。";color:"#b8a48b";font.pixelSize:root.base-3;wrapMode:Text.Wrap}
     GoldButton{text:"刪除此板塊";enabled:!!root.current.id;Layout.fillWidth:true;onClicked:confirmDelete.open()}
    }
   }
  }
  Text{Layout.fillWidth:true;text:"等權平均｜有效覆蓋率≥70%｜不另外抓台股行情";color:"#b8a48b";font.pixelSize:root.base-4;wrapMode:Text.Wrap}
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
  }
 }
 Dialog{id:confirmDelete;title:"刪除板塊？歷史行情保留。";modal:true;anchors.centerIn:parent;standardButtons:Dialog.Yes|Dialog.No;onAccepted:{backend.removeGroup(root.current.id);root.selectedId=""}}
}
