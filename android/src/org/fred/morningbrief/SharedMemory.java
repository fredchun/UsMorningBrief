package org.fred.morningbrief;
import android.Manifest;
import android.app.Activity;
import android.content.*;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import java.io.*;
public final class SharedMemory {
 static final int REQUEST=7014;
 static volatile String result="";
 static volatile boolean picking=false;
 static java.lang.ref.WeakReference<Activity> active=new java.lang.ref.WeakReference<>(null);
 static void attach(Activity a){active=new java.lang.ref.WeakReference<>(a);}
 static Activity activity(Context c){return c instanceof Activity?(Activity)c:active.get();}
 static File target(){return new File(Environment.getExternalStorageDirectory(),"Documents/DaFuGui/finance_english_memory.sqlite");}
 public static String path(Context c){return target().getAbsolutePath();}
 public static String legacyPath(Context c){return new File(Environment.getExternalStorageDirectory(),"DaFuGui/Data/finance_english_memory.sqlite").getAbsolutePath();}
 public static boolean allowed(Context c){return Build.VERSION.SDK_INT>=30?Environment.isExternalStorageManager():c.checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)==PackageManager.PERMISSION_GRANTED;}
 public static void grant(Context c){Activity a=activity(c);if(a==null){result="無法開啟權限設定；請重新開啟程式";return;}a.runOnUiThread(()->{try{if(Build.VERSION.SDK_INT>=30)a.startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,Uri.parse("package:"+c.getPackageName())));else a.requestPermissions(new String[]{Manifest.permission.READ_EXTERNAL_STORAGE,Manifest.permission.WRITE_EXTERNAL_STORAGE},REQUEST);}catch(Exception e){result="無法開啟權限設定";}});}
 public static void pick(Context c){Activity a=activity(c);if(a==null){result="無法開啟檔案選擇器；請重新開啟程式";return;}if(!allowed(c)||target().exists()||picking)return;a.runOnUiThread(()->{if(picking)return;picking=true;try{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");a.startActivityForResult(i,REQUEST);}catch(Exception e){picking=false;result="無法開啟檔案選擇器";}});}
 static void selected(Context c,int code,Intent i){if(code!=Activity.RESULT_OK||i==null||i.getData()==null){picking=false;return;}Uri u=i.getData();new Thread(()->{File dst=target(),tmp=new File(dst.getPath()+".incoming");boolean ok=false;try{if(!allowed(c)||dst.exists())throw new IOException();File dir=dst.getParentFile();if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException();try(InputStream in=c.getContentResolver().openInputStream(u);FileOutputStream out=new FileOutputStream(tmp)){if(in==null)throw new IOException();byte[] buf=new byte[65536];long n=0;for(int k;(k=in.read(buf))!=-1;){n+=k;if(n>256L*1024*1024)throw new IOException();out.write(buf,0,k);}out.getFD().sync();}ok=true;}catch(Exception e){tmp.delete();}finally{result=ok?"ok":"匯入失敗，原資料未修改";picking=false;}}).start();}
 public static String takeImport(Context c){String s=result;result="";return s;}
}
