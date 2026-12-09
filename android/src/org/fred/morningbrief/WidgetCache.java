package org.fred.morningbrief;
import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.content.*;
import org.json.*;
public final class WidgetCache {
 static final String PREF="morning_widgets";
 static JSONObject read(Context c){try{return new JSONObject(c.getSharedPreferences(PREF,0).getString("snapshot","{}"));}catch(JSONException e){return new JSONObject();}}
 public static void publish(Context c,String json){try{new JSONObject(json);}catch(JSONException e){return;}c.getSharedPreferences(PREF,0).edit().putString("snapshot",json).apply();AppWidgetManager m=AppWidgetManager.getInstance(c);new MarketWidget().onUpdate(c,m,m.getAppWidgetIds(new ComponentName(c,MarketWidget.class)));new VocabWidget().onUpdate(c,m,m.getAppWidgetIds(new ComponentName(c,VocabWidget.class)));}
 static PendingIntent open(Context c,String route,int request){Intent i=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());if(i==null)return null;i.putExtra("morning_route",route);i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_SINGLE_TOP);return PendingIntent.getActivity(c,request,i,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);}
 static PendingIntent send(Context c,Class<?> cls,String action,int id,int extra){Intent i=new Intent(c,cls).setAction(action).putExtra("id",id).putExtra("value",extra);i.setData(android.net.Uri.parse("morningbrief://widget/"+action+"/"+id+"/"+extra));return PendingIntent.getBroadcast(c,0,i,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);}
}
