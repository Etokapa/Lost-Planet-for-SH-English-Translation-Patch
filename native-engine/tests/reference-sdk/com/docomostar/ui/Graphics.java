package com.docomostar.ui;
// Oracle-only substitute for SDK native color conversion in AppGB.<clinit>.
// No drawing, emulator implementation or original-game code is included here.
public final class Graphics {
    public static int getColorOfRGB(int red,int green,int blue){return (red&255)<<16|(green&255)<<8|(blue&255);}
    public static int getColorOfName(int name){if(name==0)return 0;if(name==7)return 0xffffff;throw new IllegalArgumentException("Unexpected oracle color name: "+name);}
}
