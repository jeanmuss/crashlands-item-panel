/* ABI: Win64 PFUNC_YYGML event, Aurie 2.0.2 + YYTK 5.0.0. */
typedef void (*GuiEvent)(void*,void*);
typedef int (*GetInstanceObject)(void*,int,void**);
static GuiEvent original_gui;
static BuiltinFunction find_instance,number_instances;
static GetInstanceObject get_instance_object;
static void *gui_interface;

static int lookup_character_id(ProbeValue v,int *id){
    if(v.kind==15 || v.kind==7) *id=v.value.integer;
    else if(v.kind==0 && v.value.real>=100000. && v.value.real<=2147483647.
            && v.value.real==(int)v.value.real) *id=(int)v.value.real;
    else return 0;
    return *id>=100000;
}

static void *resolve_current_player(void *ui){
    /* IDs are from this build's OBJT table. Fail closed on ambiguous rooms. */
    const int blocked[]={602,574,315,363,364,365,366,367,368,369,596};
    ProbeValue args[2]={0},out={0};
    void *player=NULL;
    double value;
    int id;
    size_t i;
    if(!ui || !instance_exists_fn) return NULL;
    for(i=0;i<sizeof(blocked)/sizeof(blocked[0]);i++){
        args[0].value.real=blocked[i];out.kind=5;
        instance_exists_fn(&out,ui,ui,1,args);
        if(!scalar_result(&out,&value) || value!=0.) return NULL;
    }
    args[0].value.real=283; /* o_character */
    out.kind=5;
    number_instances(&out,ui,ui,1,args);
    if(!scalar_result(&out,&value) || value!=1.) return NULL;
    out.kind=5;
    find_instance(&out,ui,ui,2,args);
    if(!lookup_character_id(out,&id)) return NULL;
    if(get_instance_object(gui_interface,id,&player)!=0) return NULL;
    return player;
}

static void after_input_gui(void *self,void *other){
    static int first=1;
    original_gui(self,other);
    if(first){
        FILE *log=fopen("MaterialPanel.log","a");
        if(log){fprintf(log,"GUI_DISPATCH_READY thread=%lu\n",GetCurrentThreadId());fclose(log);}
        first=0;
    }
    poll_material(self,GetTickCount());
}

static int install_gui_dispatch(void *module,void *interface,void **vt){
    typedef int (*Lookup)(void*,const char*,void**);
    typedef int (*Hook)(void*,const void*,void*,void*,void**);
    Lookup lookup=(Lookup)vt[4];
    Hook hook=(Hook)resolve("MmCreateHook");
    unsigned char *base=(unsigned char*)GetModuleHandleW(NULL);
    unsigned char *event=base+0xedf910;
    const unsigned char signature[]={0x40,0x53,0x48,0x83,0xec,0x40,0x48,0x8b,0x1d,0x73,0x70,0x59,0x01};
    struct {const char *data;size_t length;} name={"CrashlandsInputDraw",0};
    unsigned char *toolkit=(unsigned char*)GetModuleHandleW(L"YYToolkit.dll");
    /* The SDK snapshots labelled 5.0 use different interface layouts. */
    if(!toolkit || vt[25]!=(void*)(toolkit+0xf170)) return 1;
    if(!hook || memcmp(event,signature,sizeof(signature))) return 1;
    if(lookup(interface,"instance_find",(void**)&find_instance) || !find_instance) return 1;
    if(lookup(interface,"instance_number",(void**)&number_instances) || !number_instances) return 1;
    gui_interface=interface;get_instance_object=(GetInstanceObject)vt[25];
    name.length=strlen(name.data);
    return hook(module,&name,event,after_input_gui,(void**)&original_gui);
}
