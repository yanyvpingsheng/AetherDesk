import android.accessibilityservice.AccessibilityServiceInfo;
import android.app.UiAutomation;
import android.os.Bundle;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.SystemClock;
import android.view.KeyCharacterMap;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityWindowInfo;
import android.util.Base64;
import java.util.List;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;

// One interactive edit, via the USB shell, on the selected secondary display.
// No resident service, no IME switch, no clipboard. Never emit field contents.
public final class QuestText {
    static final int SET=AccessibilityNodeInfo.ACTION_SET_TEXT;
    static final int SELECT=AccessibilityNodeInfo.ACTION_SET_SELECTION;
    static final int MAX=16384;
    static final class Change {
        String next; int caret;
        Change(String before,int a,int b,String text) {
            if(a<0||b<0||a>before.length()||b>before.length()||before.length()>MAX)throw new IllegalArgumentException();
            int first=Math.min(a,b),last=Math.max(a,b);
            if((first<before.length()&&Character.isLowSurrogate(before.charAt(first)))||
               (last<before.length()&&Character.isLowSurrogate(before.charAt(last))))throw new IllegalArgumentException();
            next=before.substring(0,first)+text+before.substring(last);
            caret=first+text.length();
        }
        Bundle textArgs(){
            Bundle b=new Bundle();b.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE,next);return b;
        }
        Bundle cursorArgs(){
            Bundle b=new Bundle();b.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT,caret);
            b.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT,caret);return b;
        }
    }
    static String input() throws Exception {
        String line=new BufferedReader(new InputStreamReader(System.in,StandardCharsets.US_ASCII)).readLine();
        if(line==null||line.length()>512)throw new IllegalArgumentException();
        String s=new String(Base64.decode(line,Base64.NO_WRAP),StandardCharsets.UTF_8);
        if(s.length()<1||s.length()>96||s.indexOf('\ufffd')>=0)throw new IllegalArgumentException();
        for(int i=0;i<s.length();++i)if(Character.isISOControl(s.charAt(i)))throw new IllegalArgumentException();
        return s;
    }
    static boolean usable(AccessibilityNodeInfo n,String pkg) {
        return n!=null && pkg.equals(String.valueOf(n.getPackageName())) && n.isEditable() && n.isEnabled() &&
          n.isFocused() && n.isVisibleToUser() && !n.isPassword() && n.getActionList().contains(AccessibilityNodeInfo.AccessibilityAction.ACTION_SET_TEXT);
    }
    static String before(AccessibilityNodeInfo n){
        if(n.isShowingHintText()||n.getText()==null)return "";
        return n.getText().toString();
    }
    static int commit(AccessibilityNodeInfo n,String pkg,String text){
        if(!usable(n,pkg)||!n.refresh()||!usable(n,pkg))return 7;
        String old=before(n);
        int a=n.getTextSelectionStart(),b=n.getTextSelectionEnd();
        if(old.isEmpty()&&a<=0&&b<=0){a=0;b=0;}
        int limit=n.getMaxTextLength();
        Change c=new Change(old,a,b,text);
        if(limit>=0&&c.next.length()>limit)return 8;
        if(!n.refresh()||!usable(n,pkg)||!old.equals(before(n))||(!old.isEmpty()&&
           (a!=n.getTextSelectionStart()||b!=n.getTextSelectionEnd())))return 9;
        if(!n.performAction(SET,c.textArgs()))return 10;
        for(int i=0;i<4;i++){
            if(n.refresh()&&usable(n,pkg)&&c.next.equals(before(n))){
                if(n.getTextSelectionStart()!=c.caret||n.getTextSelectionEnd()!=c.caret)n.performAction(SELECT,c.cursorArgs());
                return 0;
            }
            SystemClock.sleep(25);
        }
        return 11;
    }
    static boolean focused(int display,String pkg)throws Exception {
        Process p=new ProcessBuilder("/system/bin/dumpsys","window","displays").start();
        int id=-1;boolean matched=false,other=false;
        try(BufferedReader in=new BufferedReader(new InputStreamReader(p.getInputStream(),StandardCharsets.UTF_8))){
            String line;
            while((line=in.readLine())!=null){
                line=line.trim();
                if(line.startsWith("Display: mDisplayId="))id=Integer.parseInt(line.substring("Display: mDisplayId=".length()).split(" ")[0]);
                if(line.startsWith("mCurrentFocus=Window{")&&line.contains(" u0 "+pkg+"/")){
                    if(id==display)matched=true;else other=true;
                }
            }
        }
        return p.waitFor()==0&&matched&&!other;
    }
    static int operate(int display,String pkg,String text) throws Exception {
        if(display<1||display>100000||!pkg.matches("[a-zA-Z0-9_]+(\\.[a-zA-Z0-9_]+)+"))return 2;
        HandlerThread h=new HandlerThread("QuestText");h.start();
        Class<?> type=Class.forName("android.app.IUiAutomationConnection");
        Object connection=Class.forName("android.app.UiAutomationConnection").getConstructor().newInstance();
        UiAutomation ui=UiAutomation.class.getConstructor(Looper.class,type).newInstance(h.getLooper(),connection);
        boolean connected=false,probe=text==null;
        try{
            UiAutomation.class.getMethod("connect",int.class).invoke(ui,UiAutomation.FLAG_DONT_SUPPRESS_ACCESSIBILITY_SERVICES);
            connected=true;
            AccessibilityServiceInfo info=ui.getServiceInfo();
            info.flags|=AccessibilityServiceInfo.FLAG_RETRIEVE_INTERACTIVE_WINDOWS;
            ui.setServiceInfo(info);
            boolean saw=false;
            for(int attempt=0;attempt<7;attempt++){
                if(attempt!=0)SystemClock.sleep(40);
                AccessibilityNodeInfo current=ui.getRootInActiveWindow();
                if(current!=null&&pkg.equals(String.valueOf(current.getPackageName()))&&focused(display,pkg)){
                    AccessibilityNodeInfo field=current.findFocus(AccessibilityNodeInfo.FOCUS_INPUT);
                    saw=true;
                    if(probe){System.out.println("activeAppVerified=true editable="+usable(field,pkg));return 0;}
                    if(usable(field,pkg))return commit(field,pkg,text);
                }
                List<AccessibilityWindowInfo> windows=ui.getWindowsOnAllDisplays().get(display);
                if(windows==null)continue;
                for(AccessibilityWindowInfo w:windows){
                    if(w.getDisplayId()!=display||!w.isFocused()||w.getType()!=AccessibilityWindowInfo.TYPE_APPLICATION)continue;
                    AccessibilityNodeInfo root=w.getRoot();
                    if(root==null)continue;
                    if(!pkg.equals(String.valueOf(root.getPackageName())))return 4;
                    saw=true;
                    AccessibilityNodeInfo field=root.findFocus(AccessibilityNodeInfo.FOCUS_INPUT);
                    if(probe){System.out.println("displayVerified=true editable="+usable(field,pkg));return 0;}
                    if(usable(field,pkg))return commit(field,pkg,text);
                }
            }
            return saw?6:5;
        }finally{
            try{if(connected)UiAutomation.class.getMethod("disconnect").invoke(ui);}finally{h.quitSafely();}
        }
    }
    static int check() throws Exception {
        boolean mapped=KeyCharacterMap.load(KeyCharacterMap.VIRTUAL_KEYBOARD).getEvents("你好".toCharArray())!=null;
        System.out.println("keyboardMapsHan="+mapped);
        Change c=new Change("前替换后",3,1,"中文");
        if(!"前中文后".equals(c.next)||c.caret!=3)return 31;
        android.text.SpannableStringBuilder test=new android.text.SpannableStringBuilder("前替换后");
        CharSequence written=c.textArgs().getCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE);
        if(written==null)return 32;
        test.replace(0,test.length(),written);
        Bundle b=c.cursorArgs();
        android.text.Selection.setSelection(test,b.getInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT),b.getInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT));
        if(!"前中文后".contentEquals(test)||android.text.Selection.getSelectionStart(test)!=3||android.text.Selection.getSelectionEnd(test)!=3)return 33;
        if(!"中文".equals(new Change("",0,0,"中文").next)||!"测试中文".equals(new Change("测试",2,2,"中文").next))return 34;
        System.out.println("androidTextBuffer=true unicode=true selection=true");
        return 0;
    }
    public static void main(String[] args) {
        int code=2;
        boolean diagnostic=args.length>0&&!"put".equals(args[0]);
        try{
            if(Looper.getMainLooper()==null)Looper.prepareMainLooper();
            if(args.length==1&&args[0].equals("check"))code=check();
            else if(args.length==1&&args[0].equals("verify"))code="你好，Quest 2".equals(input())?check():35;
            else if(args.length==3&&args[0].equals("probe"))code=operate(Integer.parseInt(args[1]),args[2],null);
            else if(args.length==3&&args[0].equals("put"))code=operate(Integer.parseInt(args[1]),args[2],input());
        }catch(Throwable e){if(diagnostic)e.printStackTrace();code=25;}
        if(diagnostic)System.out.println("status="+code);
        System.exit(code);
    }
}
