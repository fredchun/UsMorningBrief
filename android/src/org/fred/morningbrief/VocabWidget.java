package org.fred.morningbrief;
import android.appwidget.*;
import android.content.*;
import android.os.Bundle;
import android.widget.RemoteViews;
import android.util.TypedValue;
import android.view.View;
import org.json.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.atomic.AtomicBoolean;
public class VocabWidget extends AppWidgetProvider {
 static final int[] ROW={R.id.vocab_row_0,R.id.vocab_row_1,R.id.vocab_row_2,R.id.vocab_row_3,R.id.vocab_row_4},WORD={R.id.vocab_word_0,R.id.vocab_word_1,R.id.vocab_word_2,R.id.vocab_word_3,R.id.vocab_word_4},KK={R.id.vocab_kk_0,R.id.vocab_kk_1,R.id.vocab_kk_2,R.id.vocab_kk_3,R.id.vocab_kk_4},ZH={R.id.vocab_zh_0,R.id.vocab_zh_1,R.id.vocab_zh_2,R.id.vocab_zh_3,R.id.vocab_zh_4};
 private static final ExecutorService worker=Executors.newSingleThreadExecutor();
 private static final AtomicBoolean syncing=new AtomicBoolean(false);
 public void onUpdate(Context c,AppWidgetManager m,int[] ids){for(int id:ids)render(c,m,id);if(ids.length>0&&!WidgetCache.read(c).has("vocab")&&SharedMemory.allowed(c))sync(c);}
 public void onAppWidgetOptionsChanged(Context c,AppWidgetManager m,int id,Bundle options){render(c,m,id);}
 static void renderAll(Context c,AppWidgetManager m){for(int id:m.getAppWidgetIds(new ComponentName(c,VocabWidget.class)))render(c,m,id);}
 private void sync(Context c){if(!syncing.compareAndSet(false,true))return;
  final PendingResult pending=goAsync();final Context app=c.getApplicationContext();
  renderAll(app,AppWidgetManager.getInstance(app));
  worker.execute(()->{try{WidgetCache.syncVocab(app);}finally{syncing.set(false);renderAll(app,AppWidgetManager.getInstance(app));pending.finish();}});
 }
 static int pageSize(AppWidgetManager m,int id){int height=m.getAppWidgetOptions(id).getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT,240);return height>=235?5:height>=195?4:3;}
 static void render(Context c,AppWidgetManager m,int id){
  JSONObject root=WidgetCache.read(c);JSONArray a=root.optJSONArray("vocab");int count=a==null?0:a.length(),per=pageSize(m,id),pages=Math.max(1,(count+per-1)/per);
  SharedPreferences p=c.getSharedPreferences(WidgetCache.PREF,0);
  int offset=Math.max(0,p.getInt("offset_"+id,p.getInt("page_"+id,0)*5));
  int page=Math.min(offset/per,pages-1);
  RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.morning_vocab);
  v.setTextViewText(R.id.vocab_header,"財經英文｜"+count+" 字");
  v.setOnClickPendingIntent(R.id.vocab_header,WidgetCache.open(c,"vocab",103));
  v.setTextViewText(R.id.vocab_sync,syncing.get()?"同步中":"同步");
  v.setOnClickPendingIntent(R.id.vocab_sync,WidgetCache.send(c,VocabWidget.class,"sync",id,0));
  for(int j=0;j<5;j++){
   v.setViewVisibility(ROW[j],j<per?View.VISIBLE:View.GONE);if(j>=per)continue;
   JSONObject w=a==null?null:a.optJSONObject(page*per+j);
   String word=w==null?"":w.optString("word");
   v.setTextViewText(WORD[j],word);v.setTextViewText(KK[j],w==null?"":w.optString("kk"));v.setTextViewText(ZH[j],w==null?"":w.optString("zh"));
   v.setTextViewTextSize(WORD[j],TypedValue.COMPLEX_UNIT_SP,per==5?21:23);
   v.setOnClickPendingIntent(ROW[j],word.isEmpty()?WidgetCache.open(c,"vocab",103):WidgetCache.speak(c,id,j,word));
  }
  String status=root.optString("vocabStatus","");String label=count==0?"尚無單字｜點同步":(page+1)+" / "+pages;
  if(!status.isEmpty())label=status+(count>0?"｜快取":"");
  v.setTextViewText(R.id.vocab_page,label);v.setOnClickPendingIntent(R.id.vocab_page,WidgetCache.open(c,"vocab",103));
  v.setOnClickPendingIntent(R.id.vocab_prev,WidgetCache.send(c,VocabWidget.class,"page",id,Math.max(0,page-1)*per));
  v.setOnClickPendingIntent(R.id.vocab_next,WidgetCache.send(c,VocabWidget.class,"page",id,Math.min(pages-1,page+1)*per));
  m.updateAppWidget(id,v);
 }
 public void onReceive(Context c,Intent i){
  super.onReceive(c,i);String action=i.getAction();int id=i.getIntExtra("id",-1);
  if(id<0)return;
  if("page".equals(action)){int value=i.getIntExtra("value",-1);if(value<0)return;c.getSharedPreferences(WidgetCache.PREF,0).edit().putInt("offset_"+id,value).apply();render(c,AppWidgetManager.getInstance(c),id);}
  else if("sync".equals(action))sync(c);
  else if("speak".equals(action)){String word=i.getStringExtra("word");if(word!=null&&!word.isEmpty())WidgetSpeech.say(c,word,goAsync());}
 }
 public void onDeleted(Context c,int[] ids){for(int id:ids)c.getSharedPreferences(WidgetCache.PREF,0).edit().remove("page_"+id).remove("offset_"+id).apply();}
}
