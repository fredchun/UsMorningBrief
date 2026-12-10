package org.fred.morningbrief;
import android.content.*;
import android.os.*;
import android.speech.tts.TextToSpeech;
import java.util.Locale;
import org.qtproject.qt.android.bindings.QtActivity;
public class BriefActivity extends QtActivity {
 private static volatile String route="";private static TextToSpeech tts;private static boolean ready=false;private static String pending="";
 private synchronized static void accept(Intent i){if(i!=null){String s=i.getStringExtra("morning_route");if(s!=null){String article=i.getStringExtra("article_json");route="article".equals(s)&&article!=null?"article:"+article:s;i.removeExtra("morning_route");i.removeExtra("article_json");}}}
 @Override public void onCreate(Bundle b){SharedMemory.attach(this);super.onCreate(b);accept(getIntent());}
 @Override public void onNewIntent(Intent i){super.onNewIntent(i);setIntent(i);accept(i);}
 public static synchronized String takeRoute(Context c){String s=route;route="";return s;}
 public static void speak(Context c,String word){new Handler(Looper.getMainLooper()).post(()->{pending=word;if(tts==null){tts=new TextToSpeech(c.getApplicationContext(),status->{ready=status==TextToSpeech.SUCCESS&&tts.setLanguage(Locale.US)>=0;if(ready)tts.speak(pending,TextToSpeech.QUEUE_FLUSH,null,"brief");});}else if(ready)tts.speak(word,TextToSpeech.QUEUE_FLUSH,null,"brief");});}
}
