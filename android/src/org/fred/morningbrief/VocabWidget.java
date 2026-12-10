package org.fred.morningbrief;
import android.appwidget.*;
import android.content.*;
import android.os.Bundle;
import android.widget.RemoteViews;
import android.view.View;
import org.json.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.atomic.AtomicBoolean;
public class VocabWidget extends AppWidgetProvider {
 private static final ExecutorService worker=Executors.newSingleThreadExecutor();
 private static final AtomicBoolean syncing=new AtomicBoolean(false);
 public void onUpdate(Context c,AppWidgetManager m,int[] ids){for(int id:ids)render(c,m,id);if(ids.length>0&&SharedMemory.allowed(c))sync(c);}
 public void onAppWidgetOptionsChanged(Context c,AppWidgetManager m,int id,Bundle options){render(c,m,id);}
 static void renderAll(Context c,AppWidgetManager m){for(int id:m.getAppWidgetIds(new ComponentName(c,VocabWidget.class)))render(c,m,id);}
 private void sync(Context c){if(!syncing.compareAndSet(false,true))return;
  final PendingResult pending=goAsync();final Context app=c.getApplicationContext();
  renderAll(app,AppWidgetManager.getInstance(app));
  worker.execute(()->{try{WidgetCache.syncVocab(app);}finally{syncing.set(false);renderAll(app,AppWidgetManager.getInstance(app));if(pending!=null)pending.finish();}});
 }
 static void render(Context c,AppWidgetManager m,int id){
  JSONObject root=WidgetCache.read(c);JSONArray a=root.optJSONArray("vocab");int count=a==null?0:a.length();
  RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.morning_vocab);
  v.setTextViewText(R.id.vocab_header,"財經英文｜"+count+" 字");
  v.setOnClickPendingIntent(R.id.vocab_header,WidgetCache.open(c,"vocab",103));
  v.setTextViewText(R.id.vocab_sync,syncing.get()?"同步中":"同步");
  v.setOnClickPendingIntent(R.id.vocab_sync,WidgetCache.send(c,VocabWidget.class,"sync",id,0));
  String status=root.optString("vocabStatus","");
  v.setTextViewText(R.id.vocab_status,status);v.setViewVisibility(R.id.vocab_status,status.isEmpty()?View.GONE:View.VISIBLE);
  WidgetListService.attach(c,v,R.id.vocab_list,R.id.vocab_empty,id,"vocab");
  m.updateAppWidget(id,v);m.notifyAppWidgetViewDataChanged(id,R.id.vocab_list);
 }
 public void onReceive(Context c,Intent i){
  super.onReceive(c,i);String action=i.getAction();int id=i.getIntExtra("id",-1);if(id<0)return;
  if("sync".equals(action))sync(c);
  else if("speak".equals(action)){String word=i.getStringExtra("word");if(word!=null&&!word.isEmpty())WidgetSpeech.say(c,word,goAsync());}
 }
 public void onDeleted(Context c,int[] ids){for(int id:ids)c.getSharedPreferences(WidgetCache.PREF,0).edit().remove("page_"+id).remove("offset_"+id).apply();}
}