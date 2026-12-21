import java.lang.reflect.*;
import sun.misc.Unsafe;

// Build-only procTrigger/OllEnemyDeadCheck calls, no game window or renderer.
public final class OriginalTriggerProbe {
    static void set(Object object,String name,Object value)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);f.set(object,value);}
    static Object get(Object object,String name)throws Exception{Field f=GameMain.class.getDeclaredField(name);f.setAccessible(true);return f.get(object);}
    static void poseCase(Unsafe memory,int type,int state,int angle,int walking,int reverse,int ground,int frame)throws Exception{
        GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
        // New-suit bytecode contains getClass checks when reading inlined Mgr3d
        // motion constants. Supply identity only; no constructor/renderer runs.
        if(type!=0)set(game,"m3d",memory.allocateInstance(Mgr3d.class));
        for(String name:new String[]{"playerRelativeBodyTargetAng","playerRelativeBodyAng","playerAnimUpperAng","playerAng","aimAng","playerPos"})set(game,name,new ESVector());
        ((ESVector)get(game,"playerAng")).v[1]=angle;
        set(game,"pRideVital",new SVitalElem());set(game,"playerState",state);set(game,"playerIsMove",walking!=0);set(game,"isPlayerMoveBack",reverse!=0);set(game,"isPlayerOnGround",ground!=0);set(game,"playerMoveFrames",frame);set(game,"playerStateContinueFrame",frame);set(game,"GmGameMode",1);
        Method pose=GameMain.class.getDeclaredMethod(type==0?"DriveDummyVitalOldOldPause3":"DriveDummyVitalNewPause3");pose.setAccessible(true);
        boolean rendererBoundary=false;
        try{pose.invoke(game);}catch(InvocationTargetException failure){
            Throwable cause=failure.getCause();
            if(type!=0||!(cause instanceof NullPointerException)||cause.getMessage()==null||!cause.getMessage().contains("Mgr3d.SetObjPos("))throw failure;
            rendererBoundary=true; // Old helper completes pose selection before its first renderer call.
        }
        if(type==0&&!rendererBoundary)throw new IllegalStateException("Old suit pose did not reach expected renderer boundary");
        System.out.println("vehiclePose,"+type+","+state+","+angle+","+walking+","+reverse+","+ground+","+frame+","+get(game,"playerAnimCode")+","+get(game,"playerAnimFrame"));
    }
    public static void main(String[] args)throws Exception{
        Field field=Unsafe.class.getDeclaredField("theUnsafe");field.setAccessible(true);Unsafe memory=(Unsafe)field.get(null);
        Method request=GameMain.class.getDeclaredMethod("DriveReqForManByUser");request.setAccessible(true);
        // Actual held-key bits, with no new-press bits. Supply only stationary
        // request inputs: no MoveMan3, graphics, audio or phone application runs.
        for(int mode=0;mode<2;mode++)for(int state:new int[]{0,13,70})for(int held=1;held<=3;held++)for(int ground=0;ground<2;ground++)for(int ammo=0;ammo<2;ammo++)for(int anchorFlag=0;anchorFlag<2;anchorFlag++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            for(Field f:GameMain.class.getDeclaredFields())if(!Modifier.isStatic(f.getModifiers())&&f.getType()==ESVector.class){f.setAccessible(true);f.set(game,new ESVector());}
            SPlayerWeapon[] weapons={new SPlayerWeapon(),new SPlayerWeapon(),new SPlayerWeapon()};
            weapons[0].type=0;weapons[0].isEnable=true;weapons[0].isEnableShot=true;weapons[0].nRestBullets=600;weapons[0].nRestFillingBullets=20;
            weapons[2].type=4;weapons[2].isEnable=true;weapons[2].nRestBullets=ammo;
            SWeaponData[] specs=new SWeaponData[5];for(int i=0;i<5;i++){specs[i]=new SWeaponData();specs[i].nMaxFillingBullets=20;}
            set(game,"playerWeapons",weapons);set(game,"weaponDatas",specs);set(game,"nPlayerWeapons",1);set(game,"playerCurWeaponIdx",0);
            set(game,"ctrlMode",mode);set(game,"aimORman",11);set(game,"normalORzoom",20);set(game,"playerState",state);set(game,"playerStateRestFrame",state==0?0:12);set(game,"isPlayerOnGround",ground!=0);set(game,"anchorFlag",anchorFlag);
            CanvMain.tmpkeyon=0;CanvMain.tmpkeys=((held&1)!=0?1<<(mode==1?AppGB.key_config_3:AppGB.key_config_asterrisk):0)|((held&2)!=0?1<<(mode==1?AppGB.key_config_sharp:AppGB.key_config_5):0);
            request.invoke(game);
            System.out.println("playerRequest,"+mode+","+state+","+held+","+ground+","+ammo+","+anchorFlag+","+get(game,"playerState")+","+((Boolean)get(game,"AncFlag")?1:0));
        }
        CanvMain.tmpkeys=CanvMain.tmpkeyon=0;set(null,"ctrlMode",0);
        Method empty=GameMain.class.getDeclaredMethod("OllEnemyDeadCheck");empty.setAccessible(true);
        for(int mode:new int[]{0,1,2,5})for(int type:new int[]{10,12,13,23})for(int state=0;state<4;state++)for(int lifetime:new int[]{-1,0,1,3}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);
            set(game,"Point",new ESVector());set(game,"playerPos",new ESVector());
            SEnemyElem enemy=new SEnemyElem();enemy.type=type;enemy.isEnable=(state&1)!=0;enemy.isReservation=(state&2)!=0;enemy.isDead=state==0;enemy.isDum=(state&1)!=0;
            set(game,"enemyElems",new SEnemyElem[]{enemy});set(game,"nEnemyElems",1);set(game,"nKillEnemies",state);
            t_TRIGGERDATA trigger=new t_TRIGGERDATA();trigger.dwType=4;trigger.nParam[0]=mode;trigger.nParam[1]=0;trigger.nParam[2]=2;trigger.nAliveCounter=lifetime;
            set(game,"Trigger",new t_TRIGGERDATA[]{trigger});
            t_EVENTDATA event=new t_EVENTDATA();event.dwType=20;event.nParam[0]=1;event.nParam[1]=1;set(game,"Event",new t_EVENTDATA[]{event});
            for(int call=0;call<4;call++){
                if(mode==0&&call==2)enemy.isDum=(state&1)!=0;
                game.EventFlag=0;empty.invoke(game);game.procTrigger();
                System.out.println("enemyTrigger,"+mode+","+type+","+state+","+lifetime+","+call+","+game.EventFlag+","+get(game,"iDeadCnt"));
            }
        }
        for(int type:new int[]{4,5})for(int initial=0;initial<2;initial++)for(int condition=0;condition<2;condition++)for(int lifetime:new int[]{-1,0,1,3}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);ESVector player=new ESVector();set(game,"playerPos",player);
            SStageObjElem object=new SStageObjElem();object.type=type;object.checkRange=10;object.pos.set();set(game,"stageObjElems",new SStageObjElem[]{object});
            SStageObjElem.OBJ_TR_FLAG[0]=(short)initial;
            t_TRIGGERDATA trigger=new t_TRIGGERDATA();trigger.dwType=7;trigger.nParam[0]=1;trigger.nAliveCounter=lifetime;trigger.dwStartArNum=1;set(game,"Trigger",new t_TRIGGERDATA[]{trigger});
            t_EVENTDATA toggle=new t_EVENTDATA();toggle.dwType=6;
            t_EVENTDATA event=new t_EVENTDATA();event.dwType=20;event.nParam[0]=1;event.nParam[1]=1;set(game,"Event",new t_EVENTDATA[]{toggle,event});
            for(int call=0;call<6;call++){
                boolean enabled=call!=1&&call!=2,active=call==2?condition==0:call==4?false:call==5?true:condition!=0;
                toggle.nParam[1]=call==2?2:enabled?1:0;game.procEvent(0);
                player.set((type==4?active:!active)?0:200,0,0);game.EventFlag=0;game.procTrigger();
                System.out.println("objectTrigger,"+type+","+initial+","+condition+","+lifetime+","+call+","+(enabled?1:0)+","+(active?1:0)+","+game.EventFlag+","+(SStageObjElem.OBJ_TR_FLAG[0]>0?1:0));
            }
        }
        Method list=GameMain.class.getDeclaredMethod("ListRideableVitals");list.setAccessible(true);
        Method ride=GameMain.class.getDeclaredMethod("ChangeRideVitalState");ride.setAccessible(true);CanvMain.tmpkeyon=0;
        for(int distance:new int[]{0,299,300,301})for(int height:new int[]{0,1000})for(int ground=0;ground<2;ground++)for(int anchor=0;anchor<2;anchor++)for(int mounted=0;mounted<2;mounted++)for(int initial=0;initial<2;initial++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);set(game,"playerPos",new ESVector());
            SVitalElem[] suits=new SVitalElem[]{new SVitalElem(),new SVitalElem(),new SVitalElem()};SVitalElem suit=suits[0];suit.isEnable=true;suit.life=4000;suit.heat=100000;suit.pos.set(distance,height,0);suit.isOneGetIn=initial!=0;
            set(game,"vitalElems",suits);set(game,"nVitals",1);set(game,"pRideVital",suit);set(game,"isPlayerRideVital",mounted!=0);set(game,"isPlayerOnGround",ground!=0);set(game,"AncFlag",anchor!=0);set(game,"playerState",1000);
            list.invoke(game);boolean candidate=get(game,"pEnableRideVital")!=null;ride.invoke(game);
            t_TRIGGERDATA trigger=new t_TRIGGERDATA();trigger.dwType=7;trigger.nAliveCounter=1;set(game,"Trigger",new t_TRIGGERDATA[]{trigger});
            t_EVENTDATA event=new t_EVENTDATA();event.dwType=20;event.nParam[0]=1;event.nParam[1]=1;set(game,"Event",new t_EVENTDATA[]{event});game.procTrigger();
            System.out.println("vehicleEntry,"+distance+","+height+","+ground+","+anchor+","+mounted+","+initial+","+(candidate?1:0)+","+(suit.isOneGetIn?1:0)+","+game.EventFlag);
        }
        for(int mounted=0;mounted<2;mounted++)for(int distance:new int[]{0,299})for(int height:new int[]{0,1000})for(int yaw:new int[]{-90,90}){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);ESVector player=new ESVector();player.set(7,5,-11);set(game,"playerPos",player);
            for(String name:new String[]{"playerAng","playerTargetAng","aimAng"})set(game,name,new ESVector());
            ((ESVector)get(game,"playerAng")).v[1]=13;((ESVector)get(game,"aimAng")).v[1]=13;
            Mgr3d renderer=(Mgr3d)memory.allocateInstance(Mgr3d.class);renderer.Smgr=(SMgr3dMember)memory.allocateInstance(SMgr3dMember.class);set(game,"m3d",renderer);
            SVitalElem[] suits=new SVitalElem[]{new SVitalElem(),new SVitalElem(),new SVitalElem()};SVitalElem suit=suits[0];suit.isEnable=true;suit.life=4000;suit.heat=300000;suit.pos.set(7+distance,5+height,-11);suit.ang.v[1]=yaw;suit.isRide=mounted!=0;suit.isOneGetIn=mounted!=0;
            set(game,"vitalElems",suits);set(game,"nVitals",1);set(game,"pRideVital",suit);set(game,"isPlayerRideVital",mounted!=0);set(game,"isPlayerOnGround",true);set(game,"playerState",mounted!=0?1000:0);set(game,"isSpecialIgnoreDamage",true);set(game,"nSpecialIgnoreDamageRestFrames",9);
            list.invoke(game);CanvMain.tmpkeyon=1<<AppGB.key_config_soft_2;ride.invoke(game);CanvMain.tmpkeyon=0;
            System.out.println("vehicleToggle,"+mounted+","+distance+","+height+","+yaw+","+player.v[0]+","+player.v[1]+","+player.v[2]+","+((ESVector)get(game,"playerAng")).v[1]+","+((Boolean)get(game,"isPlayerRideVital")?1:0)+","+get(game,"playerState")+","+((Boolean)get(game,"isSpecialIgnoreDamage")?1:0)+","+get(game,"nSpecialIgnoreDamageRestFrames"));
        }
        Method useHeat=GameMain.class.getDeclaredMethod("UseHeat");useHeat.setAccessible(true);
        Method recover=GameMain.class.getDeclaredMethod("RecoverLife");recover.setAccessible(true);
        for(int mounted=0;mounted<2;mounted++)for(int deficit:new int[]{0,1,20})for(int energy:new int[]{0,450,1000,2000,2451})for(int frame:new int[]{0,12,13})for(int initial=0;initial<2;initial++){
            int maximum=mounted!=0?4000:1000,life=Math.max(0,maximum-deficit);if(life==0&&initial!=0)continue;
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);SVitalElem suit=new SVitalElem();suit.life=life;suit.lifeMax=maximum;suit.heat=energy;
            set(game,"pRideVital",suit);set(game,"isPlayerRideVital",mounted!=0);set(game,"playerLife",life);set(game,"playerLifeMax",maximum);set(game,"playerHeat",energy);set(game,"playerLastDamageGameFrame",0);set(game,"isNowAutoRecover",initial!=0);
            for(int call=0;call<3;call++){
                set(game,"gameFrame",frame+call);useHeat.invoke(game);recover.invoke(game);
                int hp=mounted!=0?suit.life:(Integer)get(game,"playerLife"),heat=mounted!=0?suit.heat:(Integer)get(game,"playerHeat");
                System.out.println("vitality,"+mounted+","+deficit+","+energy+","+frame+","+initial+","+call+","+hp+","+heat+","+((Boolean)get(game,"isNowAutoRecover")?1:0));
            }
        }
        for(int type=0;type<2;type++){
            for(int angle:new int[]{-180,-136,-135,-46,-45,45,46,135,180})for(int walking=0;walking<2;walking++)for(int reverse=0;reverse<2;reverse++)for(int ground=0;ground<2;ground++)for(int frame:new int[]{1,15,16})
                poseCase(memory,type,walking!=0?1011:1000,angle,walking,reverse,ground,frame);
            for(int state:new int[]{1013,1014,1020,1030,1040})for(int frame:new int[]{0,1,10})poseCase(memory,type,state,0,0,0,1,frame);
        }
        Method exact=GameMain.class.getDeclaredMethod("PosCheck2D",ESVector.class,ESVector.class);exact.setAccessible(true);
        for(int distance:new int[]{0,1,299,300})for(int height:new int[]{0,1000})for(int ground=0;ground<2;ground++)for(int anchor=0;anchor<2;anchor++)for(int enabled=0;enabled<2;enabled++)for(int life=0;life<2;life++)for(int heat=0;heat<2;heat++){
            GameMain game=(GameMain)memory.allocateInstance(GameMain.class);ESVector player=new ESVector();set(game,"playerPos",player);set(game,"isReqInitGame",true);set(game,"isPlayerOnGround",ground!=0);set(game,"AncFlag",anchor!=0);
            SVitalElem[] suits=new SVitalElem[]{new SVitalElem(),new SVitalElem(),new SVitalElem()};SVitalElem suit=suits[0];suit.isEnable=enabled!=0;suit.life=life*4000;suit.heat=heat*100000;suit.pos.set(distance,height,0);set(game,"vitalElems",suits);set(game,"nVitals",1);
            list.invoke(game);boolean mount=get(game,"pEnableRideVital")!=null&&(Boolean)exact.invoke(game,suit.pos,player);
            System.out.println("vehicleStart,"+distance+","+height+","+ground+","+anchor+","+enabled+","+life+","+heat+","+(mount?1:0));
        }
    }
}
