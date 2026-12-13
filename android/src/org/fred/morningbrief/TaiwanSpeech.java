package org.fred.morningbrief;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.speech.tts.TextToSpeech;
import android.widget.Toast;
import java.util.Locale;
public final class TaiwanSpeech {
 private static TextToSpeech tts;
 private static boolean ready=false;
 private static String pending="";
 private static final Handler main=new Handler(Looper.getMainLooper());
 public static void speak(Context ctx,String text){
  Context app=ctx.getApplicationContext();
  main.post(()->{
   pending=text;
   if(tts==null){
    tts=new TextToSpeech(app,status->main.post(()->{
     ready=status==TextToSpeech.SUCCESS&&tts.setLanguage(Locale.TAIWAN)>=0;
     if(ready)play();else Toast.makeText(app,"手機尚未安裝繁體中文語音",Toast.LENGTH_LONG).show();
    }));
   }else if(ready)play();else Toast.makeText(app,"中文語音準備中或未安裝",Toast.LENGTH_SHORT).show();
  });
 }
 private static void play(){
  if(!ready||pending.isEmpty())return;
  tts.stop();String text=pending;pending="";
  int max=Math.min(3000,TextToSpeech.getMaxSpeechInputLength());
  for(int start=0;start<text.length();){
   int end=Math.min(text.length(),start+max);
   if(end<text.length()&&Character.isHighSurrogate(text.charAt(end-1)))end--;
   tts.speak(text.substring(start,end),start==0?TextToSpeech.QUEUE_FLUSH:TextToSpeech.QUEUE_ADD,null,"twnews-"+start);
   start=end;
  }
 }
 public static void stop(){main.post(()->{pending="";if(tts!=null)tts.stop();});}
}
