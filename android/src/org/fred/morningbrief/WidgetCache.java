package org.fred.morningbrief;
import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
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
 public static void publish(Context c,String json){
  try{synchronized(WidgetCache.class){
   JSONObject root=new JSONObject(json),old=read(c);
   if(root.has("vocab")){
    root.put("vocab",compact(root.optJSONArray("vocab"))).put("vocabSynced",System.currentTimeMillis()).put("vocabStatus","");revision++;
   }else{
    if(old.has("vocab"))root.put("vocab",old.optJSONArray("vocab"));
    root.put("vocabSynced",old.optLong("vocabSynced",0)).put("vocabStatus",old.optString("vocabStatus",""));
   }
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
  else if(!SharedMemory.target().isFile())error="找不到共用原庫";
  else {
   try(SQLiteDatabase db=SQLiteDatabase.openDatabase(SharedMemory.target().getAbsolutePath(),null,SQLiteDatabase.OPEN_READONLY|SQLiteDatabase.NO_LOCALIZED_COLLATORS);
       Cursor rows=db.rawQuery("SELECT word,kk,zh FROM vocab ORDER BY created_at DESC,id DESC",null)){
    while(rows.moveToNext()){String word=rows.isNull(0)?"":rows.getString(0);if(word.trim().isEmpty())continue;
     words.put(new JSONObject().put("word",word).put("kk",rows.isNull(1)?"":rows.getString(1)).put("zh",rows.isNull(2)?"":rows.getString(2)));
    }
   }catch(Exception e){error="原庫讀取失敗";}
  }
  synchronized(WidgetCache.class){
   if(before==revision){JSONObject root=read(c);try{
    if(error.isEmpty()){root.put("vocab",words).put("vocabSynced",System.currentTimeMillis());revision++;}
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
