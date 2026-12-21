package com.docomostar;
// Build-only SDK application-state adapter for CanvMain.<clinit>. Retain the
// original CanvMain key-bit logic; no application, canvas or device is started.
// This is not a runtime Star SDK implementation.
public class StarApplication {
    private static final StarApplication instance=new StarApplication();
    public static StarApplication getThisStarApplication(){return instance;}
    public int getAppState(){return 0;}
}
