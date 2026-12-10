package org.fred.morningbrief;

import android.content.Context;
import android.util.AtomicFile;
import android.util.Log;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

/** Four-index disk cache. No networking, no external-storage permission. */
final class MarketSnapshot {
 private static final String[] SYMBOLS={"^SOX","^IXIC","^DJI","^GSPC"};
 private static AtomicFile file(Context c){return new AtomicFile(new File(c.getFilesDir(),"USMarket.json"));}
 private static JSONObject load(Context c){
  try{return new JSONObject(new String(file(c).readFully(),StandardCharsets.UTF_8));}
  catch(Exception e){return new JSONObject();}
 }
 static boolean valid(JSONObject a){
  return a!=null&&a.optBoolean("ready")&&Double.isFinite(a.optDouble("pct"))&&a.optString("date").matches("[0-9]{4}-[0-9]{2}-[0-9]{2}");
 }
 static boolean stale(JSONObject a,JSONObject root){
  if(!valid(a))return true;
  long now=System.currentTimeMillis(),ts=a.optLong("marketEpoch",0),seen=a.optLong("seenEpoch",0);
  String target=root.optString("quoteDate","");
  return a.optBoolean("stale")||target.isEmpty()||!target.equals(a.optString("date"))||
    (!a.optBoolean("dailyClose",ts==0)&&ts>0&&now-ts>20*60*1000L)||
    seen<=0||(!a.optBoolean("dailyClose",ts==0)&&now-seen>24*60*60*1000L);
 }
 private static JSONObject row(JSONObject root,String s){return MarketWidget.quote(root.optJSONArray("market"),s);}
 private static JSONObject cloneRow(JSONObject a)throws Exception{return new JSONObject(a.toString());}
 private static JSONObject merge(JSONObject old,JSONObject incoming)throws Exception{
  long before=old.optLong("attemptEpoch",0),attempt=incoming.optLong("attemptEpoch",0);
  String oldDate=old.optString("quoteDate",""),target=incoming.optString("quoteDate",oldDate);
  if(target.isEmpty())target=oldDate;
  if(!oldDate.isEmpty()&&target.compareTo(oldDate)<0)return old;
  if(attempt>0&&before>attempt&&target.equals(oldDate))return old;
  JSONArray rows=new JSONArray();
  boolean newRound=incoming.has("market")&&attempt>0&&attempt>=before;
  for(String s:SYMBOLS){
   JSONObject prior=row(old,s),next=row(incoming,s),out;
   boolean nextValid=valid(next);
   if(nextValid&&(!valid(prior)||next.optString("date").compareTo(prior.optString("date"))>=0)){
    boolean same=valid(prior)&&next.optString("date").equals(prior.optString("date"));
    boolean downgrade=same&&((!prior.optBoolean("reference")&&next.optBoolean("reference"))||
      (prior.optLong("marketEpoch",0)>next.optLong("marketEpoch",0)&&!next.optBoolean("dailyClose")));
    if(downgrade){out=cloneRow(prior);out.put("stale",!target.equals(out.optString("date")));}
    else{
     out=cloneRow(next);
     long seen=incoming.optLong("updatedEpoch",0);
     if(seen<=0&&same)seen=prior.optLong("seenEpoch",0);
     out.put("seenEpoch",seen);
     out.put("stale",!target.equals(out.optString("date"))||seen<=0);
    }
   }else if(valid(prior)){
    out=cloneRow(prior);
    if(newRound||!target.equals(out.optString("date")))out.put("stale",true);
   }else out=new JSONObject().put("symbol",s).put("ready",false);
   rows.put(out);
  }
  return new JSONObject().put("schema","usmarket.v1").put("market",rows)
    .put("quoteDate",target).put("attemptEpoch",Math.max(before,attempt))
    .put("refreshing",incoming.optBoolean("refreshing",false));
 }
 static synchronized void publish(Context c,JSONObject incoming,JSONObject legacy){
  AtomicFile f=file(c);
  FileOutputStream out=null;
  try{
   JSONObject old=load(c);
   if(!old.has("market")&&legacy.has("market"))old=merge(new JSONObject(),legacy);
   if(!incoming.has("market")&&!incoming.has("quoteDate")&&!old.has("market"))return;
   JSONObject result=merge(old,incoming);
   if(result.toString().equals(load(c).toString()))return;
   out=f.startWrite();
   out.write(result.toString().getBytes(StandardCharsets.UTF_8));
   f.finishWrite(out);out=null;
  }catch(Exception e){if(out!=null)f.failWrite(out);Log.w("USMarket","Cache write failed; retaining previous file",e);}
 }
 static synchronized JSONObject read(Context c,JSONObject legacy){
  JSONObject disk=load(c);
  if(disk.has("market"))return disk;
  // One-time migration from a pre-R1.6.4 snapshot.
  if(legacy.has("market")){publish(c,legacy,new JSONObject());disk=load(c);}
  return disk;
 }
}
