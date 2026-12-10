package org.fred.morningbrief;
import android.appwidget.*;
import android.content.*;
import android.os.Bundle;
import android.widget.RemoteViews;
import android.text.SpannableStringBuilder;
import android.text.style.ForegroundColorSpan;
import android.text.Spanned;
import org.json.*;
import java.util.Locale;
public class MarketWidget extends AppWidgetProvider {
 static final String[] SYMBOLS={"^SOX","^IXIC","^DJI","^GSPC"};
 static final String[] LABELS={"費半","那指","道瓊","S&P"};
 static JSONObject quote(JSONArray a,String symbol){if(a!=null)for(int i=0;i<a.length();i++){JSONObject q=a.optJSONObject(i);if(q!=null&&symbol.equals(q.optString("symbol")))return q;}return null;}
 public void onUpdate(Context c,AppWidgetManager m,int[] ids){for(int id:ids)render(c,m,id);}
 public void onAppWidgetOptionsChanged(Context c,AppWidgetManager m,int id,Bundle options){render(c,m,id);}
 static void render(Context c,AppWidgetManager m,int id){
  JSONObject root=MarketSnapshot.read(c,WidgetCache.read(c));JSONArray q=root.optJSONArray("market");
  RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.morning_market);
  String version="";try{version=" R"+c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;}catch(Exception ignored){}
  v.setTextViewText(R.id.market_header,"美股晨間報"+version);
  v.setOnClickPendingIntent(R.id.market_header,WidgetCache.open(c,"market",101));
  v.setOnClickPendingIntent(R.id.market_refresh,WidgetCache.open(c,"refresh",104));
  SpannableStringBuilder line=new SpannableStringBuilder();
  for(int j=0;j<SYMBOLS.length;j++){
   if(j>0)line.append(j==2?"\n":"  ");
   JSONObject a=quote(q,SYMBOLS[j]);boolean ready=MarketSnapshot.valid(a);boolean stale=ready&&MarketSnapshot.stale(a,root);double pct=ready?a.optDouble("pct"):0;
   line.append(LABELS[j]).append(" ");int start=line.length();
   line.append(ready?String.format(Locale.US,"%+.2f%%",pct)+(a.optBoolean("reference")?"*":"")+(stale?"(舊"+a.optString("date").substring(5)+")":""):"--");
   line.setSpan(new ForegroundColorSpan(ready&&!stale?(pct>0?0xffff7777:pct<0?0xff79c58a:0xffebc58a):0xffa79985),start,line.length(),Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
  }
  v.setTextViewText(R.id.market_compact,line);v.setOnClickPendingIntent(R.id.market_compact,WidgetCache.open(c,"market",101));
  String stamp=root.optString("quoteDate","");
  int count=0,oldCount=0;boolean ref=false;for(String s:SYMBOLS){JSONObject a=quote(q,s);if(MarketSnapshot.valid(a)){if(MarketSnapshot.stale(a,root))oldCount++;else count++;ref|=a.optBoolean("reference");}}
  long attempt=root.optLong("attemptEpoch",0);long elapsed=System.currentTimeMillis()-attempt;
  boolean running=root.optBoolean("refreshing")&&attempt>0&&elapsed>=0&&elapsed<5*60*1000L;
  String status=(running?"更新中 ":count==0?"待核 ":"")+count+"/4"+(oldCount>0?"｜舊"+oldCount:"")+(stamp.isEmpty()?"":"｜"+stamp)+(ref?" *參考":"");
  v.setTextViewText(R.id.market_time,status);
  v.setTextViewText(R.id.market_refresh,running?"更新中":"更新");
  v.setOnClickPendingIntent(R.id.market_time,WidgetCache.open(c,"market",101));
  WidgetListService.attach(c,v,R.id.news_list,R.id.news_empty,id,"news");
  m.updateAppWidget(id,v);m.notifyAppWidgetViewDataChanged(id,R.id.news_list);
 }
}