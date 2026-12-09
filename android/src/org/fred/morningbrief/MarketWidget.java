package org.fred.morningbrief;
import android.appwidget.*;
import android.content.*;
import android.widget.RemoteViews;
import org.json.*;
public class MarketWidget extends AppWidgetProvider {
 static final String[] LABELS={"NASDAQ","費半","台積電ADR","輝達","台指期夜盤","美元指數"};
 static final int[] L={R.id.market_label_0,R.id.market_label_1,R.id.market_label_2,R.id.market_label_3,R.id.market_label_4,R.id.market_label_5},V={R.id.market_value_0,R.id.market_value_1,R.id.market_value_2,R.id.market_value_3,R.id.market_value_4,R.id.market_value_5},C={R.id.market_cell_0,R.id.market_cell_1,R.id.market_cell_2,R.id.market_cell_3,R.id.market_cell_4,R.id.market_cell_5};
 public void onUpdate(Context c,AppWidgetManager m,int[] ids){JSONObject root=WidgetCache.read(c);JSONArray q=root.optJSONArray("market");for(int id:ids){RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.morning_market);for(int j=0;j<6;j++){JSONObject a=q==null?null:q.optJSONObject(j);boolean ready=a!=null&&a.optBoolean("ready")&&Double.isFinite(a.optDouble("pct"));double pct=ready?a.optDouble("pct"):0;v.setTextViewText(L[j],LABELS[j]);v.setTextViewText(V[j],ready?String.format(java.util.Locale.US,"%+.2f%%",pct):"--");v.setTextColor(V[j],ready?(pct>0?0xffff7777:pct<0?0xff79c58a:0xffebc58a):0xffa79985);v.setOnClickPendingIntent(C[j],WidgetCache.open(c,"market",101));}JSONObject n=root.optJSONObject("news");v.setTextViewText(R.id.market_news,n==null?"尚無焦點新聞":n.optString("title","尚無焦點新聞"));v.setTextViewText(R.id.market_time,"快取 "+root.optString("updated","尚未更新"));v.setOnClickPendingIntent(R.id.market_news,WidgetCache.open(c,"news",102));m.updateAppWidget(id,v);}}
}
