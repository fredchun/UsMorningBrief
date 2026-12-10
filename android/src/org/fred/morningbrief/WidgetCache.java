package org.fred.morningbrief;
import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.os.Build;
import android.widget.Toast;
import java.util.Locale;
import java.util.HashSet;
import android.content.*;
import android.database.Cursor;
import android.database.sqlite.SQLiteDatabase;
import android.net.Uri;
import org.json.*;
import java.io.File;

public final class WidgetCache {
 static final String PREF="morning_widgets";
 private static long revision=0;
 static synchronized JSONObject read(Context c){
  try{return new JSONObject(c.getSharedPreferences(PREF,0).getString("snapshot","{}"));}
  catch(JSONException e){return new JSONObject();}
 }
 private static void write(Context c,JSONObject root){
  c.getSharedPreferences(PREF,0).edit().putString("snapshot",root.toString()).apply();
 }
 private static JSONArray compact(JSONArray rows)throws JSONException{
  JSONArray out=new JSONArray();if(rows==null)return out;
  for(int i=0;i<rows.length();i++){JSONObject w=rows.optJSONObject(i);if(w==null||w.optString("word").trim().isEmpty())continue;
   out.put(new JSONObject().put("word",w.optString("word")).put("kk",w.optString("kk")).put("zh",w.optString("zh")));
  }return out;
 }
 private static JSONArray merged(JSONArray pending,JSONArray base)throws JSONException{
  JSONArray result=new JSONArray();HashSet<String> seen=new HashSet<>();
  for(JSONArray a:new JSONArray[]{pending,base})if(a!=null)for(int i=0;i<a.length();i++){JSONObject item=a.optJSONObject(i);if(item==null)continue;String key=item.optString("word").trim().toLowerCase(Locale.ROOT);if(!key.isEmpty()&&seen.add(key))result.put(item);}
  return result;
 }
 public static String info(Context c){
  AppWidgetManager m=AppWidgetManager.getInstance(c);
  return "行情 "+m.getAppWidgetIds(new ComponentName(c,MarketWidget.class)).length+" 個｜單字 "+m.getAppWidgetIds(new ComponentName(c,VocabWidget.class)).length+" 個";
 }
 public static String pin(Context c,String kind){
  if(Build.VERSION.SDK_INT<26)return "請長按桌面，選擇小工具";
  android.app.Activity a=SharedMemory.activity(c);if(a==null)return "請重新開啟 App";
  AppWidgetManager m=AppWidgetManager.getInstance(c);if(!m.isRequestPinAppWidgetSupported())return "桌面不支援直接新增，請長按桌面選擇小工具";
  ComponentName provider=new ComponentName(c,"market".equals(kind)?MarketWidget.class:VocabWidget.class);
  a.runOnUiThread(()->{try{if(!m.requestPinAppWidget(provider,null,null))Toast.makeText(a,"請長按桌面新增小工具",Toast.LENGTH_LONG).show();}catch(Exception e){Toast.makeText(a,"請長按桌面新增小工具",Toast.LENGTH_LONG).show();}});
  return "請在 Android 桌面確認新增";
 }
 public static void syncNow(Context c){
  AppWidgetManager m=AppWidgetManager.getInstance(c);int[] ids=m.getAppWidgetIds(new ComponentName(c,VocabWidget.class));
  if(ids.length>0)c.sendBroadcast(new Intent(c,VocabWidget.class).setAction("sync").putExtra("id",ids[0]));
  renderAll(c);
 }
 public static void publish(Context c,String json){
  try{synchronized(WidgetCache.class){
   JSONObject root=new JSONObject(json),old=read(c);
   MarketSnapshot.publish(c,root,old);
   // Market values now live in USMarket.json only. Leave news and vocabulary storage unchanged.
   for(String key:new String[]{"market","quoteDate","updated","updatedEpoch","attemptEpoch","refreshing","readyCount"})root.remove(key);
   JSONArray base=root.has("vocabBase")?compact(root.optJSONArray("vocabBase")):old.optJSONArray("vocabBase");
   if(base==null)base=old.optJSONArray("vocab");
   JSONArray pending=root.has("vocabPending")?compact(root.optJSONArray("vocabPending")):old.optJSONArray("vocabPending");
   if(base==null)base=new JSONArray();if(pending==null)pending=new JSONArray();
   root.put("vocabBase",base).put("vocabPending",pending).put("vocab",merged(pending,base));
   if(root.has("vocabBase")&&(new JSONObject(json).has("vocabBase")||new JSONObject(json).has("vocabPending")))revision++;
   if(new JSONObject(json).has("vocabBase"))root.put("vocabSynced",System.currentTimeMillis()).put("vocabStatus","");
   else root.put("vocabSynced",old.optLong("vocabSynced",0)).put("vocabStatus",old.optString("vocabStatus",""));
   write(c,root);
  }}catch(JSONException e){return;}
  renderAll(c);
 }
 static void renderAll(Context c){
  AppWidgetManager m=AppWidgetManager.getInstance(c);
  new MarketWidget().onUpdate(c,m,m.getAppWidgetIds(new ComponentName(c,MarketWidget.class)));
  VocabWidget.renderAll(c,m);
 }
 // Read the existing database, never create or migrate it. Old snapshot is retained
 // on permission / I/O errors. Publish never overwrites a newer app DB snapshot.
 static void syncVocab(Context c){
  long before;synchronized(WidgetCache.class){before=revision;}
  JSONArray words=new JSONArray();String error="";
  if(!SharedMemory.allowed(c))error="未授權｜請開 App";
  else if(!SharedMemory.target().isFile())error="SQLite 未載入";
  else {
   try(SQLiteDatabase db=SQLiteDatabase.openDatabase(SharedMemory.target().getAbsolutePath(),null,SQLiteDatabase.OPEN_READONLY|SQLiteDatabase.NO_LOCALIZED_COLLATORS);
       Cursor rows=db.rawQuery("SELECT word,kk,zh FROM vocab ORDER BY created_at DESC,id DESC",null)){
    while(rows.moveToNext()){String word=rows.isNull(0)?"":rows.getString(0);if(word.trim().isEmpty())continue;
     words.put(new JSONObject().put("word",word).put("kk",rows.isNull(1)?"":rows.getString(1)).put("zh",rows.isNull(2)?"":rows.getString(2)));
    }
   }catch(Exception e){error="SQLite 讀取失敗";}
  }
  synchronized(WidgetCache.class){
   if(before==revision){JSONObject root=read(c);try{
    if(error.isEmpty()){root.put("vocabBase",words).put("vocab",merged(root.optJSONArray("vocabPending"),words)).put("vocabSynced",System.currentTimeMillis());revision++;}
    root.put("vocabStatus",error);write(c,root);
   }catch(JSONException ignored){}}
  }
  VocabWidget.renderAll(c,AppWidgetManager.getInstance(c));
 }
 static PendingIntent open(Context c,String route,int request){
  Intent i=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());if(i==null)return null;
  i.putExtra("morning_route",route);i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_SINGLE_TOP);
  return PendingIntent.getActivity(c,request,i,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);
 }
 static PendingIntent send(Context c,Class<?> cls,String action,int id,int extra){
  Intent i=new Intent(c,cls).setAction(action).putExtra("id",id).putExtra("value",extra);
  i.setData(Uri.parse("morningbrief://widget/"+action+"/"+id+"/"+extra));
  return PendingIntent.getBroadcast(c,0,i,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);
 }
 static PendingIntent speak(Context c,int id,int slot,String word){
  Intent i=new Intent(c,VocabWidget.class).setAction("speak").putExtra("id",id).putExtra("word",word);
  i.setData(new Uri.Builder().scheme("morningbrief").authority("widget").appendPath("speak").appendPath(Integer.toString(id)).appendPath(Integer.toString(slot)).appendPath(word).build());
  return PendingIntent.getBroadcast(c,0,i,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);
 }
}
