package org.fred.morningbrief;
import android.appwidget.*;
import android.content.*;
import android.os.Bundle;
import android.widget.RemoteViews;
import android.util.TypedValue;
import org.json.*;
import java.util.Locale;
public class MarketWidget extends AppWidgetProvider {
 static final String[] SYMBOLS={"^IXIC","^SOX","TSM","NVDA","TAIFEX_NIGHT","DX-Y.NYB"};
 static final String[] LABELS={"NASDAQ","費半","台積電 ADR","輝達","台指期夜盤","美元指數"};
 static final int[] L={R.id.market_label_0,R.id.market_label_1,R.id.market_label_2,R.id.market_label_3,R.id.market_label_4,R.id.market_label_5},V={R.id.market_value_0,R.id.market_value_1,R.id.market_value_2,R.id.market_value_3,R.id.market_value_4,R.id.market_value_5},C={R.id.market_cell_0,R.id.market_cell_1,R.id.market_cell_2,R.id.market_cell_3,R.id.market_cell_4,R.id.market_cell_5};
 static JSONObject quote(JSONArray a,String symbol){if(a!=null)for(int i=0;i<a.length();i++){JSONObject q=a.optJSONObject(i);if(q!=null&&symbol.equals(q.optString("symbol")))return q;}return null;}
 public void onUpdate(Context c,AppWidgetManager m,int[] ids){for(int id:ids)render(c,m,id);}
 public void onAppWidgetOptionsChanged(Context c,AppWidgetManager m,int id,Bundle options){render(c,m,id);}
 static void render(Context c,AppWidgetManager m,int id){
  JSONObject root=WidgetCache.read(c);JSONArray q=root.optJSONArray("market");
  Bundle opts=m.getAppWidgetOptions(id);int width=opts.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH,250),height=opts.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT,140);
  RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.morning_market);
  String version="";try{version=" R"+c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;}catch(Exception ignored){}
  v.setTextViewText(R.id.market_header,"美股晨間報"+version);
  v.setOnClickPendingIntent(R.id.market_header,WidgetCache.open(c,"market",101));
  v.setOnClickPendingIntent(R.id.market_refresh,WidgetCache.open(c,"refresh",104));
  for(int j=0;j<6;j++){
   JSONObject a=quote(q,SYMBOLS[j]);boolean ready=a!=null&&a.optBoolean("ready")&&Double.isFinite(a.optDouble("pct"));double pct=ready?a.optDouble("pct"):0;
   v.setTextViewText(L[j],LABELS[j]);v.setTextViewText(V[j],ready?String.format(Locale.US,"%+.2f%%",pct):"--");
   v.setTextViewTextSize(V[j],TypedValue.COMPLEX_UNIT_SP,width>=320?24:19);
   v.setTextColor(V[j],ready?(pct>0?0xffff7777:pct<0?0xff79c58a:0xffebc58a):0xffa79985);
   v.setOnClickPendingIntent(C[j],WidgetCache.open(c,"market",101));
  }
  JSONObject n=root.optJSONObject("news");v.setTextViewText(R.id.market_news,n==null?"尚無焦點新聞":n.optString("title","尚無焦點新聞"));
  v.setViewVisibility(R.id.market_news,height>=145?android.view.View.VISIBLE:android.view.View.GONE);
  String updated=root.optString("updated","");String stamp=root.optString("quoteDate","");long when=root.optLong("updatedEpoch",0);
  boolean old=when>0&&System.currentTimeMillis()-when>24L*60*60*1000;
  v.setTextViewText(R.id.market_time,updated.isEmpty()?"尚未更新｜點更新":(old?"舊快取 ":"快取 ")+updated+(stamp.isEmpty()?"":"｜美股 "+stamp));
  v.setOnClickPendingIntent(R.id.market_news,WidgetCache.open(c,"news",102));v.setOnClickPendingIntent(R.id.market_time,WidgetCache.open(c,"market",101));
  m.updateAppWidget(id,v);
 }
}
