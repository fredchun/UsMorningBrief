package org.fred.morningbrief;
import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;
import java.security.KeyStore;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import java.nio.charset.StandardCharsets;
public final class SecureSettings {
 private static final String ALIAS="morningbrief-deepseek-v1";
 private static SecretKey key(boolean create)throws Exception{KeyStore ks=KeyStore.getInstance("AndroidKeyStore");ks.load(null);if(ks.containsAlias(ALIAS))return (SecretKey)ks.getKey(ALIAS,null);if(!create)return null;KeyGenerator g=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");g.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT).setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());return g.generateKey();}
 public static boolean save(Context c,String secret,String model){try{Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");cipher.init(Cipher.ENCRYPT_MODE,key(true));String data=Base64.encodeToString(cipher.doFinal(secret.getBytes(StandardCharsets.UTF_8)),Base64.NO_WRAP);return c.getSharedPreferences("secure_ai",0).edit().putString("data",data).putString("iv",Base64.encodeToString(cipher.getIV(),Base64.NO_WRAP)).putString("model",model).putBoolean("pending_sql",true).commit();}catch(Exception e){return false;}}
 public static String load(Context c){try{SharedPreferences p=c.getSharedPreferences("secure_ai",0);String data=p.getString("data",""),iv=p.getString("iv","");SecretKey k=key(false);if(k==null||data.isEmpty()||iv.isEmpty())return "";Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");cipher.init(Cipher.DECRYPT_MODE,k,new GCMParameterSpec(128,Base64.decode(iv,Base64.NO_WRAP)));return new String(cipher.doFinal(Base64.decode(data,Base64.NO_WRAP)),StandardCharsets.UTF_8);}catch(Exception e){return "";}}
 public static boolean pending(Context c){return c.getSharedPreferences("secure_ai",0).getBoolean("pending_sql",false);}
 public static void synced(Context c){c.getSharedPreferences("secure_ai",0).edit().putBoolean("pending_sql",false).commit();}
 public static String model(Context c){return c.getSharedPreferences("secure_ai",0).getString("model","deepseek-v4-flash");}
}
