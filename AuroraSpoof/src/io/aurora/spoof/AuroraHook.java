package io.aurora.spoof;

import android.opengl.GLES10;
import android.opengl.GLES20;
import android.os.Build;
import android.os.Process;
import android.system.Os;
import android.system.StructUtsname;

import java.io.File;
import java.io.FilenameFilter;
import java.io.FileFilter;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.IXposedHookZygoteInit;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.XposedHelpers;
import de.robv.android.xposed.callbacks.XC_LoadPackage;

public final class AuroraHook implements IXposedHookZygoteInit, IXposedHookLoadPackage {
    private static String sModulePath;
    private static volatile boolean sHooked = false;

    private static native void nativeInit(String fakeDir);
    private static native void nativeRefreshHooks();

    @Override
    public void initZygote(StartupParam startupParam) {
        sModulePath = startupParam.modulePath;
    }

    @Override
    public void handleLoadPackage(XC_LoadPackage.LoadPackageParam lpparam) {
        if (lpparam == null || "android".equals(lpparam.packageName)) return;
        if ("io.aurora.spoof".equals(lpparam.packageName)) return;
        if (sHooked) return;
        sHooked = true;

        String realArch = System.getProperty("os.arch", "");
        loadNativeLibrary(realArch, lpparam);
        hookBuildFields();
        hookJavaSysInfo();
        hookGpuStrings(lpparam.classLoader);
        hookCpuDirListing();
        hookLibraryLoaders();
    }

    private static void loadNativeLibrary(String realArch, XC_LoadPackage.LoadPackageParam lpparam) {
        try {
            if (sModulePath == null) return;
            File modDir = new File(sModulePath).getParentFile();
            if (modDir == null) return;

            boolean is64 = Process.is64Bit();
            List<String> candidates = new ArrayList<>();
            if (realArch.contains("86") || realArch.contains("i686") || realArch.contains("i386")) {
                candidates.add(is64 ? "x86_64" : "x86");
                candidates.add(is64 ? "arm64" : "arm");
            } else {
                candidates.add(is64 ? "arm64" : "arm");
                candidates.add(is64 ? "x86_64" : "x86");
            }

            String fakeDir = (lpparam.appInfo != null && lpparam.appInfo.dataDir != null)
                    ? lpparam.appInfo.dataDir + "/cache/.as"
                    : "/data/local/tmp/.as";

            for (String abi : candidates) {
                File so = new File(new File(modDir, "lib/" + abi), "libauroraspoof.so");
                if (so.exists()) {
                    try {
                        System.load(so.getAbsolutePath());
                        nativeInit(fakeDir);
                        return;
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                }
            }
        } catch (Throwable t) {
            XposedBridge.log("AuroraSpoof native load failed: " + t);
        }
    }

    private static void hookBuildFields() {
        try {
            XposedHelpers.setStaticObjectField(Build.class, "HARDWARE", "qcom");
            XposedHelpers.setStaticObjectField(Build.class, "BOARD", "pineapple");
            XposedHelpers.setStaticObjectField(Build.class, "SUPPORTED_ABIS",
                    new String[]{"arm64-v8a", "armeabi-v7a", "armeabi"});
            XposedHelpers.setStaticObjectField(Build.class, "SUPPORTED_64_BIT_ABIS",
                    new String[]{"arm64-v8a"});
            XposedHelpers.setStaticObjectField(Build.class, "SUPPORTED_32_BIT_ABIS",
                    new String[]{"armeabi-v7a", "armeabi"});
            XposedHelpers.setStaticObjectField(Build.class, "CPU_ABI", "arm64-v8a");
            XposedHelpers.setStaticObjectField(Build.class, "CPU_ABI2", "armeabi-v7a");
            if (Build.VERSION.SDK_INT >= 31) {
                XposedHelpers.setStaticObjectField(Build.class, "SOC_MODEL", "SM8650");
                XposedHelpers.setStaticObjectField(Build.class, "SOC_MANUFACTURER", "QTI");
            }
        } catch (Throwable t) {
            XposedBridge.log(t);
        }
    }

    private static void hookJavaSysInfo() {
        try {
            XposedHelpers.findAndHookMethod(Runtime.class, "availableProcessors", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    param.setResult(8);
                }
            });
        } catch (Throwable t) {
            XposedBridge.log(t);
        }

        try {
            XposedHelpers.findAndHookMethod(System.class, "getProperty", String.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    if ("os.arch".equals(param.args[0])) {
                        param.setResult("aarch64");
                    }
                }
            });
            XposedHelpers.findAndHookMethod(System.class, "getProperty", String.class, String.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    if ("os.arch".equals(param.args[0])) {
                        param.setResult("aarch64");
                    }
                }
            });
        } catch (Throwable t) {
            XposedBridge.log(t);
        }

        try {
            XposedHelpers.findAndHookMethod(Os.class, "uname", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    Object res = param.getResult();
                    if (res instanceof StructUtsname) {
                        XposedHelpers.setObjectField(res, "machine", "aarch64");
                    }
                }
            });
        } catch (Throwable t) {
            XposedBridge.log(t);
        }
    }

    private static void hookGpuStrings(ClassLoader cl) {
        XC_MethodHook glHook = new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam param) {
                if (param.args == null || param.args.length == 0 || !(param.args[0] instanceof Integer)) {
                    return;
                }
                int key = (Integer) param.args[0];
                if (key == GLES20.GL_RENDERER) {
                    param.setResult("Adreno (TM) 750");
                } else if (key == GLES20.GL_VENDOR) {
                    param.setResult("Qualcomm");
                }
            }
        };

        try {
            XposedHelpers.findAndHookMethod(GLES20.class, "glGetString", int.class, glHook);
        } catch (Throwable t) {
            XposedBridge.log(t);
        }
        try {
            XposedHelpers.findAndHookMethod(GLES10.class, "glGetString", int.class, glHook);
        } catch (Throwable t) {
            XposedBridge.log(t);
        }
        try {
            XposedHelpers.findAndHookMethod("com.google.android.gles_jni.GLImpl", cl,
                    "glGetString", int.class, glHook);
        } catch (Throwable ignored) {
        }
    }

    private static void hookLibraryLoaders() {
        XC_MethodHook refreshHook = new XC_MethodHook() {
            @Override
            protected void afterHookedMethod(MethodHookParam param) {
                try {
                    nativeRefreshHooks();
                } catch (Throwable ignored) {
                }
            }
        };
        try {
            XposedHelpers.findAndHookMethod(System.class, "loadLibrary", String.class, refreshHook);
            XposedHelpers.findAndHookMethod(System.class, "load", String.class, refreshHook);
        } catch (Throwable ignored) {
        }
    }

    private static void hookCpuDirListing() {
        final String cpuDir = "/sys/devices/system/cpu";

        try {
            XposedHelpers.findAndHookMethod(File.class, "list", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    File f = (File) param.thisObject;
                    if (f != null && cpuDir.equals(f.getPath()) && param.getResult() instanceof String[]) {
                        param.setResult(ensureEightCpuNames((String[]) param.getResult(), null));
                    }
                }
            });
            XposedHelpers.findAndHookMethod(File.class, "list", FilenameFilter.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    File f = (File) param.thisObject;
                    if (f != null && cpuDir.equals(f.getPath()) && param.getResult() instanceof String[]) {
                        param.setResult(ensureEightCpuNames((String[]) param.getResult(),
                                (FilenameFilter) param.args[0], f));
                    }
                }
            });
            XposedHelpers.findAndHookMethod(File.class, "listFiles", new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    File f = (File) param.thisObject;
                    if (f != null && cpuDir.equals(f.getPath()) && param.getResult() instanceof File[]) {
                        param.setResult(ensureEightCpuFiles((File[]) param.getResult(), null, null));
                    }
                }
            });
            XposedHelpers.findAndHookMethod(File.class, "listFiles", FileFilter.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    File f = (File) param.thisObject;
                    if (f != null && cpuDir.equals(f.getPath()) && param.getResult() instanceof File[]) {
                        param.setResult(ensureEightCpuFiles((File[]) param.getResult(),
                                (FileFilter) param.args[0], null));
                    }
                }
            });
            XposedHelpers.findAndHookMethod(File.class, "listFiles", FilenameFilter.class, new XC_MethodHook() {
                @Override
                protected void afterHookedMethod(MethodHookParam param) {
                    File f = (File) param.thisObject;
                    if (f != null && cpuDir.equals(f.getPath()) && param.getResult() instanceof File[]) {
                        param.setResult(ensureEightCpuFiles((File[]) param.getResult(),
                                null, (FilenameFilter) param.args[0]));
                    }
                }
            });
        } catch (Throwable t) {
            XposedBridge.log(t);
        }
    }

    private static String[] ensureEightCpuNames(String[] orig, FilenameFilter filter) {
        return ensureEightCpuNames(orig, filter, new File("/sys/devices/system/cpu"));
    }

    private static String[] ensureEightCpuNames(String[] orig, FilenameFilter filter, File dir) {
        List<String> list = new ArrayList<>(Arrays.asList(orig));
        for (int i = 0; i < 8; i++) {
            String name = "cpu" + i;
            if (!list.contains(name) && (filter == null || filter.accept(dir, name))) {
                list.add(name);
            }
        }
        return list.toArray(new String[0]);
    }

    private static File[] ensureEightCpuFiles(File[] orig, FileFilter ff, FilenameFilter fnf) {
        File dir = new File("/sys/devices/system/cpu");
        List<File> list = new ArrayList<>(Arrays.asList(orig));
        for (int i = 0; i < 8; i++) {
            String name = "cpu" + i;
            File cand = new File(dir, name);
            boolean exists = false;
            for (File f : list) {
                if (name.equals(f.getName())) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                if ((ff == null || ff.accept(cand)) && (fnf == null || fnf.accept(dir, name))) {
                    list.add(cand);
                }
            }
        }
        return list.toArray(new File[0]);
    }
}
