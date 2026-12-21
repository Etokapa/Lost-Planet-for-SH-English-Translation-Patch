import com.sun.jdi.*;
import com.sun.jdi.connect.*;
import com.sun.jdi.event.*;
import com.sun.jdi.request.*;
import java.io.*;
import java.nio.file.*;
import java.time.*;
import java.util.*;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;

/** Build-only JDI recorder. Controls only its own newly launched reference VM. */
public final class ReferenceCapture {
    static Value field(ObjectReference object,String name){Field field=object.referenceType().fieldByName(name);if(field==null)throw new IllegalArgumentException("Missing reference field "+name);return field.isStatic()?object.referenceType().getValue(field):object.getValue(field);}
    static int integer(ObjectReference object,String name){return ((PrimitiveValue)field(object,name)).intValue();}
    static boolean bool(ObjectReference object,String name){return ((BooleanValue)field(object,name)).booleanValue();}
    static String vector(ObjectReference object){ArrayReference values=(ArrayReference)field(object,"v");return "["+((PrimitiveValue)values.getValue(0)).floatValue()+","+((PrimitiveValue)values.getValue(1)).floatValue()+","+((PrimitiveValue)values.getValue(2)).floatValue()+"]";}
    static ClassType type(VirtualMachine vm,String name){var types=vm.classesByName(name);return types.isEmpty()?null:(ClassType)types.getFirst();}
    static int key(ClassType app,String name){return ((PrimitiveValue)app.getValue(app.fieldByName(name))).intValue();}
    static String anchorState(ObjectReference game){
        return ",\"anchorEnabled\":"+bool(game,"isEnableAnchor")+",\"anchorHooked\":"+bool(game,"isHookAnchor")+
            ",\"anchorForward\":"+bool(game,"isAnchorFront")+",\"anchorSpeed\":"+integer(game,"anchorSpeed")+
            ",\"anchorPullFrame\":"+integer(game,"anchorPullFrame")+",\"playerUpper\":"+integer(game,"playerUplevel")+",\"stateFrame\":"+integer(game,"playerStateContinueFrame")+
            ",\"anchorPosition\":"+vector((ObjectReference)field(game,"anchorPos"))+
            ",\"anchorStart\":"+vector((ObjectReference)field(game,"anchorStartPos"))+
            ",\"anchorAngles\":"+vector((ObjectReference)field(game,"anchorShotAng"));
    }
    static String grenadeState(ObjectReference game){
        ArrayReference slots=(ArrayReference)field(game,"grenadeElems");StringJoiner result=new StringJoiner(",","[","]");
        for(Value value:slots.getValues()){ObjectReference grenade=(ObjectReference)value;
            result.add("{\"enabled\":"+bool(grenade,"isEnable")+",\"bomb\":"+bool(grenade,"isBomb")+",\"grounded\":"+bool(grenade,"isOnGround")+
                ",\"restFrame\":"+integer(grenade,"restFrame")+",\"speed\":"+integer(grenade,"speed")+",\"upLevel\":"+integer(grenade,"upperLevel")+
                ",\"yaw\":"+((PrimitiveValue)field(grenade,"dirAngY")).floatValue()+",\"power\":"+integer(grenade,"power")+
                ",\"position\":"+vector((ObjectReference)field(grenade,"pos"))+"}");}
        return ",\"grenades\":"+result;
    }
    static boolean grenadeActive(ObjectReference game){
        for(Value value:((ArrayReference)field(game,"grenadeElems")).getValues())if(bool((ObjectReference)value,"isEnable"))return true;return false;
    }
    static float[] coordinates(ObjectReference object){
        ArrayReference values=(ArrayReference)field(object,"v");float[] result=new float[3];for(int i=0;i<3;i++)result[i]=((PrimitiveValue)values.getValue(i)).floatValue();return result;
    }
    static int grenadeButtons(ClassType app,ObjectReference game,boolean wall){
        if(integer(game,"playerState")!=0)return 0;
        ObjectReference weapon=(ObjectReference)((ArrayReference)field(game,"playerWeapons")).getValue(2);
        if(integer(weapon,"nRestBullets")>0){
            if(wall){float[] angles=coordinates((ObjectReference)field(game,"playerAng")),position=coordinates((ObjectReference)field(game,"playerPos"));
                // Approach the authored scenery by normal movement, then throw
                // into its nearby visible collision wall. Never teleport.
                double dx=1200-position[0],dz=4900-position[2],distance=Math.hypot(dx,dz);
                double target=distance>80?Math.toDegrees(Math.atan2(dx,dz)):-160;
                double error=Math.IEEEremainder(target-angles[1],360);int turn=1<<key(app,error<0?"key_config_right":"key_config_left");
                if(Math.abs(error)>12)return turn;
                if(distance>80)return (1<<key(app,"key_config_up"))|(Math.abs(error)>3?turn:0);
                if(Math.abs(error)>3)return turn;}
            return 1<<key(app,integer(game,"ctrlMode")==1?"key_config_sharp":"key_config_5");
        }
        ObjectReference pickup=null;double nearest=Double.POSITIVE_INFINITY;float[] position=coordinates((ObjectReference)field(game,"playerPos"));
        for(Value value:((ArrayReference)field(game,"placeWeaponElems")).getValues()){
            ObjectReference item=(ObjectReference)value;if(!bool(item,"isEnable")||integer(item,"type")!=4)continue;
            float[] p=coordinates((ObjectReference)field(item,"pos"));double distance=Math.hypot(p[0]-position[0],p[2]-position[2]);
            if(distance<nearest){nearest=distance;pickup=item;}}
        if(pickup==null)throw new IllegalStateException("No authored grenade pickup is available; refusing to grant ammunition");
        if(bool(game,"isEnablePickUpWeaponValid")){
            ObjectReference offered=(ObjectReference)field(game,"pEnablePickUpWeapon");
            if(offered!=null&&integer(offered,"type")==4)return 1<<key(app,"key_config_soft_2");
        }
        float[] goal=coordinates((ObjectReference)field(pickup,"pos")),angles=coordinates((ObjectReference)field(game,"playerAng"));
        double error=Math.IEEEremainder(Math.toDegrees(Math.atan2(goal[0]-position[0],goal[2]-position[2]))-angles[1],360);
        int turn=1<<key(app,error<0?"key_config_right":"key_config_left");
        if(Math.abs(error)>12)return turn;
        if(nearest<80)return 0; // Wait for ordinary landing/pickup eligibility.
        return (1<<key(app,"key_config_up"))|(Math.abs(error)>3?turn:0);
    }
    static int anchorHookButtons(ClassType app,ObjectReference game){
        if(integer(game,"playerState")!=0)return 0;
        float[] position=coordinates((ObjectReference)field(game,"playerPos")),angles=coordinates((ObjectReference)field(game,"playerAng"));
        double dx=1200-position[0],dz=4700-position[2],distance=Math.hypot(dx,dz);
        double target=distance>80?Math.toDegrees(Math.atan2(dx,dz)):-160;
        double error=Math.IEEEremainder(target-angles[1],360);int turn=1<<key(app,error<0?"key_config_right":"key_config_left");
        if(Math.abs(error)>12)return turn;
        if(distance>80)return (1<<key(app,"key_config_up"))|(Math.abs(error)>3?turn:0);
        if(Math.abs(error)>3)return turn;
        return 1<<key(app,integer(game,"ctrlMode")==1?"key_config_3":"key_config_asterrisk");
    }
    static void buttons(VirtualMachine vm,ClassType canvas,int held,int pressed,int released)throws Exception{
        canvas.setValue(canvas.fieldByName("tmpkeys"),vm.mirrorOf(held));
        canvas.setValue(canvas.fieldByName("tmpkeyon"),vm.mirrorOf(pressed));
        canvas.setValue(canvas.fieldByName("tmpkeyoff"),vm.mirrorOf(released));
    }
    static String quote(Path path){return "\""+path.toAbsolutePath()+"\"";}
    static void drain(InputStream input,Path output){Thread.ofPlatform().daemon().start(()->{try(input;OutputStream file=Files.newOutputStream(output)){input.transferTo(file);}catch(IOException ignored){}});}
    static long randomState(ObjectReference game){try{
        ObjectReference wrapper=(ObjectReference)field(game,"Ran"),random=(ObjectReference)field(wrapper,"Ran"),seed=(ObjectReference)field(random,"seed");
        return ((PrimitiveValue)field(seed,"value")).longValue();
    }catch(Exception unsupported){return -1;}}
    static void screenshot(VirtualMachine vm,ThreadReference thread,Path output)throws Exception{
        ClassType runtimeType=type(vm,"opendoja.host.DoJaRuntime");
        ObjectReference runtime=(ObjectReference)runtimeType.invokeMethod(thread,runtimeType.methodsByName("current").getFirst(),List.of(),ObjectReference.INVOKE_SINGLE_THREADED);
        ObjectReference image=(ObjectReference)runtime.invokeMethod(thread,runtime.referenceType().methodsByName("presentedFrameSnapshot").getFirst(),List.of(),ObjectReference.INVOKE_SINGLE_THREADED);
        if(image==null)throw new IOException("Reference runtime has no presented frame");image.disableCollection();
        try{
            int width=((PrimitiveValue)image.invokeMethod(thread,image.referenceType().methodsByName("getWidth","()I").getFirst(),List.of(),ObjectReference.INVOKE_SINGLE_THREADED)).intValue();
            int height=((PrimitiveValue)image.invokeMethod(thread,image.referenceType().methodsByName("getHeight","()I").getFirst(),List.of(),ObjectReference.INVOKE_SINGLE_THREADED)).intValue();
            if(width<1||height<1||width>4096||height>4096)throw new IOException("Invalid reference image dimensions");
            Method pixelsMethod=image.referenceType().methodsByName("getRGB").stream().filter(method->method.argumentTypeNames().size()==7).findFirst().orElseThrow();
            ArrayReference raw=(ArrayReference)image.invokeMethod(thread,pixelsMethod,Arrays.asList(vm.mirrorOf(0),vm.mirrorOf(0),vm.mirrorOf(width),vm.mirrorOf(height),null,vm.mirrorOf(0),vm.mirrorOf(width)),ObjectReference.INVOKE_SINGLE_THREADED);
            int[] pixels=new int[width*height];var values=raw.getValues();for(int i=0;i<pixels.length;i++)pixels[i]=((PrimitiveValue)values.get(i)).intValue();
            BufferedImage captured=new BufferedImage(width,height,BufferedImage.TYPE_INT_ARGB);captured.setRGB(0,0,width,height,pixels,0,width);
            if(!ImageIO.write(captured,"png",output.toFile()))throw new IOException("Reference PNG writer unavailable");
        }finally{image.enableCollection();}
    }
    public static void main(String[] args)throws Exception{
        if(args.length<3||args.length>4)throw new IllegalArgumentException("ReferenceCapture <original package> <OpenDoJa jar> <new isolated output> [turn|anchor|grenade|grenade-wall]");
        String scenario=args.length==4?args[3]:"turn";if(!Set.of("turn","anchor","anchor-hook","grenade","grenade-wall").contains(scenario))throw new IllegalArgumentException("Unknown reference scenario");
        Path original=Path.of(args[0]),emulator=Path.of(args[1]),directory=Path.of(args[2]).toAbsolutePath();
        String originalJarHash=ReferencePackage.hash(original.resolve("bin/Lost_Planet.jar")),originalSpHash=ReferencePackage.hash(original.resolve("sp/Lost_Planet.sp"));
        Path jam=ReferencePackage.prepare(original,emulator,directory);VirtualMachine vm=null;Process process=null;int samples=0,menuFrames=0,oldHeld=0,lastFrame=-1;
        Instant began=Instant.now();boolean complete=false,sawAnchor=false,sawGrenade=false;int lastGrenade=-1;
        boolean sawBounce=false,sawHook=false;int firstAnchor=-1;Float launchYaw=null;
        try(PrintWriter trace=new PrintWriter(Files.newBufferedWriter(directory.resolve("frames.jsonl")))){
            LaunchingConnector connector=Bootstrap.virtualMachineManager().defaultConnector();var options=connector.defaultArguments();
            // Match the preservation runtime's normal HotSpot compatibility
            // flags up front: its re-exec wrappers otherwise leave JDI attached
            // to a waiting launcher rather than the actual game process.
            options.get("options").setValue("--enable-native-access=ALL-UNNAMED --add-opens=java.base/jdk.internal.loader=ALL-UNNAMED --add-opens=java.base/java.nio.charset=ALL-UNNAMED --add-opens=java.base/sun.nio.cs=ALL-UNNAMED -Dopendoja.launchCompatApplied=true -Dopendoja.verifyFallbackApplied=true -XX:+DisableExplicitGC -XX:TieredStopAtLevel=1 -XX:-UseOnStackReplacement -XX:-UseLoopInvariantCodeMotion -Dfile.encoding=windows-31j -Dopendoja.hostScale=1 -Dopendoja.displayRotation=none -Dopendoja.userId=REFERENCE001 -Dopendoja.openGlesRenderer=software -Dopendoja.lpsh.invincibility=false -Dopendoja.lpsh.unlimitedTeng=false -Dopendoja.lpsh.unlimitedAmmo=false -cp "+quote(directory.resolve("host/opendoja-reference.jar")));
            options.get("main").setValue("opendoja.host.JamLauncher --phone-model SH-03A "+quote(jam));
            options.get("suspend").setValue("true");vm=connector.launch(options);process=vm.process();
            System.out.println("Owned reference JVM PID="+process.pid());
            drain(process.getInputStream(),directory.resolve("reference-stdout.log"));drain(process.getErrorStream(),directory.resolve("reference-stderr.log"));
            ClassPrepareRequest prepare=vm.eventRequestManager().createClassPrepareRequest();prepare.addClassFilter("SceneMG");prepare.setSuspendPolicy(EventRequest.SUSPEND_EVENT_THREAD);prepare.enable();vm.resume();
            capture:while(Duration.between(began,Instant.now()).toSeconds()<120){
                EventSet events=vm.eventQueue().remove(1000);if(events==null)continue;
                for(Event event:events){
                    if(event instanceof ClassPrepareEvent loaded){
                        Method method=loaded.referenceType().methodsByName("proc").getFirst();BreakpointRequest breakpoint=vm.eventRequestManager().createBreakpointRequest(method.location());
                        breakpoint.setSuspendPolicy(EventRequest.SUSPEND_EVENT_THREAD);breakpoint.enable();System.out.println("Reference scene loop attached");
                    }else if(event instanceof BreakpointEvent stop){
                        ObjectReference scene=stop.thread().frame(0).thisObject();ClassType canvas=type(vm,"CanvMain"),app=type(vm,"AppGB");
                        if(canvas==null||app==null)continue;ObjectReference game=(ObjectReference)field(scene,"Gm");int held=0;
                        int canvasScene=((PrimitiveValue)canvas.getValue(canvas.fieldByName("sceneMode"))).intValue();
                        boolean playing=game!=null&&canvasScene==128&&integer(game,"sceneCode")==200&&integer(game,"gameFrame")>=3&&!bool(game,"isNewScene")&&!bool(game,"isReqInitGame");
                        if(playing){
                            int frame=integer(game,"gameFrame");if(frame<=lastFrame)throw new IllegalStateException("Reference mission clock repeated/restarted during capture");lastFrame=frame;
                            String input="idle";
                            if(scenario.equals("turn")){
                                if(samples>=10&&samples<30){held=1<<key(app,"key_config_up");input="phone-up";}
                                if(samples>=40&&samples<60){held=1<<key(app,"key_config_down");input="phone-down";}
                                if(samples>=70&&samples<80){held=1<<key(app,"key_config_left");input="phone-left";}
                                if(samples==85){held=1<<key(app,integer(game,"ctrlMode")==1?"key_config_5":"key_config_8");input="phone-quick-turn";}
                            }else if(scenario.equals("anchor")&&samples==10){held=1<<key(app,integer(game,"ctrlMode")==1?"key_config_3":"key_config_asterrisk");input="phone-anchor";}
                            else if(scenario.equals("anchor-hook")&&samples>=10&&!sawAnchor){held=anchorHookButtons(app,game);input=held==0?"idle":"phone-anchor-route";}
                            else if(scenario.startsWith("grenade")&&samples>=10&&!sawGrenade){held=grenadeButtons(app,game,scenario.equals("grenade-wall"));input=held==0?"idle":"phone-grenade-route";}
                            sawAnchor|=bool(game,"isEnableAnchor");
                            sawHook|=bool(game,"isHookAnchor");if(sawAnchor&&firstAnchor<0)firstAnchor=samples;
                            if(scenario.startsWith("grenade")&&grenadeActive(game)){sawGrenade=true;lastGrenade=samples;
                                for(Value value:((ArrayReference)field(game,"grenadeElems")).getValues()){
                                    ObjectReference slot=(ObjectReference)value;if(!bool(slot,"isEnable"))continue;
                                    float yaw=((PrimitiveValue)field(slot,"dirAngY")).floatValue();
                                    if(launchYaw==null)launchYaw=(float)(int)coordinates((ObjectReference)field(game,"aimAng"))[1];
                                    sawBounce|=yaw!=launchYaw;}}
                            ObjectReference position=(ObjectReference)field(game,"playerPos"),angles=(ObjectReference)field(game,"playerAng");
                            if(samples==0||samples==30||samples==89)screenshot(vm,stop.thread(),directory.resolve(String.format("source-%03d.png",samples)));
                            trace.println("{\"sample\":"+samples+",\"gameFrame\":"+frame+",\"scene\":"+integer(game,"sceneCode")+",\"canvasScene\":"+canvasScene+",\"chapter\":"+(integer(game,"GmAreaNo")+1)+",\"mission\":"+(integer(game,"GmMissonNo")+1)+",\"keyLayout\":"+integer(game,"Gmkey_type")+",\"controlMode\":"+integer(game,"ctrlMode")+",\"screenType\":"+integer(game,"GmScreenType")+",\"input\":\""+input+"\",\"phoneHeld\":"+held+",\"position\":"+vector(position)+",\"angles\":"+vector(angles)+",\"targetAngles\":"+vector((ObjectReference)field(game,"playerTargetAng"))+",\"cameraAngles\":"+vector((ObjectReference)field(game,"camAng"))+",\"cameraPosition\":"+vector((ObjectReference)field(game,"camPos"))+",\"aimAngles\":"+vector((ObjectReference)field(game,"aimAng"))+",\"moveRequestFrames\":"+integer(game,"playerReqMoveContinueFrames")+",\"moveStep\":"+integer(game,"playerHandleStep")+",\"health\":"+integer(game,"playerLife")+",\"heat\":"+integer(game,"playerHeat")+",\"playerState\":"+integer(game,"playerState")+",\"grounded\":"+bool(game,"isPlayerOnGround")+",\"randomState\":"+randomState(game)+anchorState(game)+(scenario.startsWith("grenade")?grenadeState(game):"")+"}");
                            trace.flush();++samples;
                            boolean enough=scenario.startsWith("grenade")?(samples>=180||(sawGrenade&&samples>=90&&samples>lastGrenade+10)):
                                scenario.equals("anchor-hook")?(samples>=180||(firstAnchor>=0&&samples>firstAnchor+40)):samples==90;
                            if(enough){complete=true;break capture;}
                        }else{
                            // Navigate the real default menus using Confirm only;
                            // never jump scenes, alter mission state or grant items.
                            // The title menu hard-codes phone Confirm (20),
                            // independently of the rotated gameplay action map.
                            if(menuFrames++%8==4)held=1<<20;
                            if(menuFrames%20==0){int mode=((PrimitiveValue)canvas.getValue(canvas.fieldByName("sceneMode"))).intValue();System.out.println("Reference boot/menu frame="+menuFrames+" scene="+mode+" game="+(game==null?"not-created":integer(game,"sceneCode")));}
                        }
                        buttons(vm,canvas,held,held&~oldHeld,oldHeld&~held);oldHeld=held;
                    }else if(event instanceof VMDeathEvent||event instanceof VMDisconnectEvent){break capture;}
                }
                events.resume();
            }
        }catch(VMDisconnectedException ended){System.out.println("Reference VM ended before the recording completed");}finally{
            if(process!=null)process.toHandle().descendants().forEach(ProcessHandle::destroy);
            if(vm!=null)try{vm.exit(0);}catch(VMDisconnectedException ignored){}
            if(process!=null&&process.isAlive())process.destroy();
        }
        if(!ReferencePackage.hash(original.resolve("bin/Lost_Planet.jar")).equals(originalJarHash)||!ReferencePackage.hash(original.resolve("sp/Lost_Planet.sp")).equals(originalSpHash))throw new IOException("Reference changed");
        Files.writeString(directory.resolve("capture-verification.json"),"{\"scenario\":\""+scenario+"\",\"anchorActivated\":"+sawAnchor+",\"anchorHookedObserved\":"+sawHook+",\"grenadeActivated\":"+sawGrenade+",\"wallRedirectionObserved\":"+sawBounce+",\"samples\":"+samples+",\"complete\":"+complete+",\"runtime\":\"preservation reference\",\"sourcePlayingOnly\":true,\"nativeComparison\":false,\"gameplayHooks\":false,\"forcedMissionState\":false,\"internetTest\":false,\"traceSha256\":\""+ReferencePackage.hash(directory.resolve("frames.jsonl"))+"\"}\n");
        if(!complete)throw new IllegalStateException("Reference capture incomplete: "+samples+" samples; inspect isolated logs");
        if(scenario.equals("anchor")&&!sawAnchor)throw new IllegalStateException("Anchor input never activated in the original game; not usable as an anchor reference");
        if(scenario.equals("anchor-hook")&&!sawHook)throw new IllegalStateException("No original wall hook observed; this is not a hooked-pull reference");
        if(scenario.startsWith("grenade")&&!sawGrenade)throw new IllegalStateException("Grenade input never activated in the original game; not usable as a grenade reference");
        if(scenario.equals("grenade-wall")&&!sawBounce)throw new IllegalStateException("No original wall redirection was observed; do not accept this as a wall-bounce reference");
        System.out.println("Reference capture complete: "+samples+" source frames; "+directory);
    }
}
