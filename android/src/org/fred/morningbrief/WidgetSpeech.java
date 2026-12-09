package org.fred.morningbrief;
import android.content.*;
import android.os.*;
import android.speech.tts.*;
import java.util.Locale;
final class WidgetSpeech {
 static void say(Context c,String word,BroadcastReceiver.PendingResult pending){Handler h=new Handler(Looper.getMainLooper());final TextToSpeech[] t={null};final boolean[] finished={false};Runnable end=()->{if(finished[0])return;finished[0]=true;if(t[0]!=null){t[0].stop();t[0].shutdown();}pending.finish();};h.postDelayed(end,8000);h.post(()->{if(word.isEmpty()){end.run();return;}try{t[0]=new TextToSpeech(c.getApplicationContext(),status->h.post(()->{if(finished[0])return;if(status!=TextToSpeech.SUCCESS||t[0].setLanguage(Locale.US)<0){end.run();return;}t[0].setOnUtteranceProgressListener(new UtteranceProgressListener(){public void onStart(String id){}public void onDone(String id){h.post(end);}public void onError(String id){h.post(end);}});if(t[0].speak(word,TextToSpeech.QUEUE_FLUSH,null,"widget")!=TextToSpeech.SUCCESS)end.run();}));}catch(Exception e){end.run();}});}
}
