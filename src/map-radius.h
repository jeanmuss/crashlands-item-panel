/* Extend the game's ordinary exploration registration by one map cell. */
static GainScript original_visit;
static ProbeValue *visit_expanded(void *self,void *other,ProbeValue *out,int count,ProbeValue **args){
    ProbeValue *returned=original_visit(self,other,out,count,args);
    double x,y;
    int dx,dy;
    if(GetPrivateProfileIntA("Map","Expand",0,".\\CrashlandsMap.ini")!=1) return returned;
    if(count!=2 || !args || !args[0] || !args[1]) return returned;
    if(!scalar_result(args[0],&x) || !scalar_result(args[1],&y)) return returned;
    if(x<-32766 || x>32766 || y<-32766 || y>32766 || x!=(int)x || y!=(int)y) return returned;
    if(character_thread!=GetCurrentThreadId() || !resolve_current_player(self)) return returned;
    for(dx=-1;dx<=1;dx++){
        for(dy=-1;dy<=1;dy++){
            ProbeValue a={0},b={0},result={0};
            ProbeValue *extra[]={&a,&b};
            if(dx==0 && dy==0) continue;
            a.value.real=x+dx;b.value.real=y+dy;result.kind=5;
            original_visit(self,other,&result,2,extra);
        }
    }
    return returned;
}
static int install_map_radius(void *module){
    typedef int (*Hook)(void*,const void*,void*,void*,void**);
    Hook hook=(Hook)resolve("MmCreateHook");
    unsigned char *site=(unsigned char*)GetModuleHandleW(NULL)+0xade850;
    const unsigned char signature[]={0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08,0x55};
    struct {const char *data;size_t length;} name={"CrashlandsMapRadius",19};
    if(!hook || memcmp(site,signature,sizeof(signature))) return 1;
    return hook(module,&name,site,visit_expanded,(void**)&original_visit);
}
