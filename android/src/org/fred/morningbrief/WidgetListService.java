package org.fred.morningbrief;
import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.content.*;
import android.net.Uri;
import android.os.Build;
import android.widget.RemoteViews;
import android.widget.RemoteViewsService;
import org.json.*;
public class WidgetListService extends RemoteViewsService {
 static final String KIND="kind";
 static void attach(Context c,RemoteViews v,int list,int empty,int id,String kind){
  Intent adapter=new Intent(c,WidgetListService.class).putExtra(KIND,kind).putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID,id);
  adapter.setData(Uri.parse("morningbrief://collection/"+kind+"/"+id));
  v.setRemoteAdapter(list,adapter);v.setEmptyView(list,empty);
  int flags=PendingIntent.FLAG_UPDATE_CURRENT|(Build.VERSION.SDK_INT>=31?PendingIntent.FLAG_MUTABLE:0);
  Intent click;
  PendingIntent template;
  if("vocab".equals(kind)){
   click=new Intent(c,VocabWidget.class).setAction("speak").putExtra("id",id).setData(Uri.parse("morningbrief://collection-click/vocab/"+id));
   template=PendingIntent.getBroadcast(c,id,click,flags);
  }else{
   click=new Intent(c,BriefActivity.class).setAction(Intent.ACTION_VIEW).putExtra("morning_route","article").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_SINGLE_TOP|Intent.FLAG_ACTIVITY_CLEAR_TOP).setData(Uri.parse("morningbrief://collection-click/news/"+id));
   template=PendingIntent.getActivity(c,id,click,flags);
  }
  v.setPendingIntentTemplate(list,template);
 }
 @Override public RemoteViewsFactory onGetViewFactory(Intent intent){return new Rows(getApplicationContext(),"vocab".equals(intent.getStringExtra(KIND)));}
 static final class Rows implements RemoteViewsFactory {
  private final Context c;private final boolean vocab;private JSONArray data=new JSONArray();
  Rows(Context c,boolean vocab){this.c=c;this.vocab=vocab;}
  public void onCreate(){onDataSetChanged();}
  public void onDataSetChanged(){
   JSONObject root=WidgetCache.read(c);JSONArray a=root.optJSONArray(vocab?"vocab":"newsList");
   if(a==null&&!vocab&&root.optJSONObject("news")!=null)a=new JSONArray().put(root.optJSONObject("news"));
   data=a==null?new JSONArray():a;
  }
  public void onDestroy(){data=new JSONArray();}
  public int getCount(){return data.length();}
  public RemoteViews getViewAt(int i){
   JSONObject row=data.optJSONObject(i);if(row==null)return null;
   Intent fill=new Intent();
   if(vocab){
    RemoteViews rv=new RemoteViews(c.getPackageName(),R.layout.widget_vocab_row);
    rv.setTextViewText(R.id.word_en,row.optString("word"));rv.setTextViewText(R.id.word_kk,row.optString("kk"));rv.setTextViewText(R.id.word_zh,row.optString("zh"));
    fill.putExtra("word",row.optString("word"));rv.setOnClickFillInIntent(R.id.word_row,fill);return rv;
   }
   RemoteViews rv=new RemoteViews(c.getPackageName(),R.layout.widget_news_row);
   rv.setTextViewText(R.id.headline_title,row.optString("title"));rv.setTextViewText(R.id.headline_meta,row.optString("source")+"｜"+row.optString("published"));
   fill.putExtra("article_json",row.toString());rv.setOnClickFillInIntent(R.id.headline_row,fill);return rv;
  }
  public RemoteViews getLoadingView(){return null;}
  public int getViewTypeCount(){return 1;}
  public long getItemId(int position){return position;}
  public boolean hasStableIds(){return false;}
 }
}
