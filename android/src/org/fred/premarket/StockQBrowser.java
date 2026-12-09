package org.fred.premarket;
import android.app.Activity;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceError;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import org.json.JSONArray;
import android.net.Uri;

public final class StockQBrowser {
    private static final Handler UI = new Handler(Looper.getMainLooper());
    private static volatile int serial = 0;
    private static volatile String response = "";
    private static WebView web;
    private static int tries;
    private static final String JS =
      "(function(){return JSON.stringify(Array.from(document.querySelectorAll('tr')).map(function(r){"
      +"var n=r.querySelector('.market-name'),p=r.querySelector('.quote-value'),"
      +"c=r.querySelector('.change'),t=r.querySelector('td small');"
      +"if(!n||!p||!c||!t)return null;"
      +"var pct=c.querySelector('strong'),points=c.querySelector('small');"
      +"if(!pct||!points||!p.innerText.trim()||!points.innerText.trim()||!/[0-9]/.test(pct.innerText))return null;"
      +"return [n.innerText,p.innerText,points.innerText,pct.innerText,t.innerText];"
      +"}).filter(Boolean));})()";
    private static void dispose(){
        if(web==null)return;
        WebView old=web;web=null;
        old.stopLoading();
        if(old.getParent() instanceof ViewGroup)((ViewGroup)old.getParent()).removeView(old);
        old.destroy();
    }
    public static void start(Context context,int request){
        serial=request;response="";
        UI.post(()->{
            if(serial!=request)return;
            dispose();tries=0;
            if(!(context instanceof Activity)){response="[]";return;}
            Activity a=(Activity)context;
            try{
                web=new WebView(a);
                web.getSettings().setJavaScriptEnabled(true);
                web.getSettings().setDomStorageEnabled(true);
                web.setWebViewClient(new WebViewClient(){
                    @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest req){
                        Uri u=req.getUrl();
                        return !"https".equals(u.getScheme())||!"m.stockq.org".equals(u.getHost());
                    }
                    @Override public void onReceivedError(WebView v,WebResourceRequest req,WebResourceError error){
                        if(req.isForMainFrame()&&serial==request)response="[]";
                    }
                });
                ViewGroup root=a.findViewById(android.R.id.content);
                if(root!=null)root.addView(web,new ViewGroup.LayoutParams(1,1));
                web.loadUrl("https://m.stockq.org/asia.php");
                UI.postDelayed(()->poll(request),1500);
            }catch(Exception e){response="[]";dispose();}
        });
    }
    private static void poll(int request){
        if(serial!=request||web==null||!response.isEmpty())return;
        if(++tries>22){response="[]";return;}
        WebView current=web;
        current.evaluateJavascript(JS,value->{
            if(serial!=request||web!=current||!response.isEmpty())return;
            try{
                String decoded=new JSONArray("["+value+"]").getString(0);
                JSONArray rows=new JSONArray(decoded);
                if(rows.length()>=8){response=decoded;return;}
            }catch(Exception ignored){}
            UI.postDelayed(()->poll(request),600);
        });
    }
    public static String result(int request){return serial==request?response:"[]";}
    public static void stop(int request){UI.post(()->{if(serial==request)dispose();});}
}
