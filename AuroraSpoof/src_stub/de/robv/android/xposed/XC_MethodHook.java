package de.robv.android.xposed;
import de.robv.android.xposed.callbacks.XCallback;
public abstract class XC_MethodHook extends XCallback {
    public class Unhook {}
    public static class MethodHookParam {
        public Object thisObject;
        public Object[] args;
        public Object getResult() { return null; }
        public void setResult(Object result) {}
    }
    protected void beforeHookedMethod(MethodHookParam param) throws Throwable {}
    protected void afterHookedMethod(MethodHookParam param) throws Throwable {}
}
