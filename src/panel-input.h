/* Only runner keyboard queries are intercepted. The companion owns this
   mutex on its UI thread for exactly as long as the panel is visible. */
static HANDLE panel_mutex;
static int awaiting_release[256];
static DWORD released_at[256];
static int was_visible;
static BuiltinFunction key_original[4];

static int panel_visible(void) {
    DWORD wait=WaitForSingleObject(panel_mutex,0);
    if(wait==WAIT_TIMEOUT) return 1;
    if(wait==WAIT_OBJECT_0 || wait==WAIT_ABANDONED) ReleaseMutex(panel_mutex);
    return 0;
}

static int suppress_key(int count,ProbeValue *args) {
    double value=0;
    int key=-1;
    if(count==1 && args && scalar_result(args,&value) && value>=0 && value<=255)
        key=(int)value;
    if(panel_visible()){
        was_visible=1;
        return 1;
    }
    if(was_visible){
        int i;
        for(i=8;i<256;i++){
            awaiting_release[i]=(GetAsyncKeyState(i)&0x8000)!=0;
            released_at[i]=0;
        }
        was_visible=0;
        return 1;
    }
    if(key>=8 && awaiting_release[key]){
        if(!(GetAsyncKeyState(key)&0x8000)){
            DWORD now=GetTickCount();
            if(!released_at[key]) released_at[key]=now;
            else if(now-released_at[key]>50) awaiting_release[key]=0;
        }
        return 1;
    }
    return 0;
}

static void query_key(int slot,ProbeValue *result,void *self,void *other,int argc,ProbeValue *argv){
    key_original[slot](result,self,other,argc,argv);
    if(suppress_key(argc,argv)){result->kind=13;result->value.real=0.;}
}
#define KEY_HANDLER(N) static void key_handler_##N(ProbeValue*r,void*s,void*o,int n,ProbeValue*a){query_key(N,r,s,o,n,a);}
KEY_HANDLER(0)
KEY_HANDLER(1)
KEY_HANDLER(2)
KEY_HANDLER(3)

static int install_keyboard(void *module,void *interface,void **vt,FILE *log){
    const char *names[]={"keyboard_check","keyboard_check_pressed","keyboard_check_released","keyboard_check_direct"};
    BuiltinFunction handlers[]={key_handler_0,key_handler_1,key_handler_2,key_handler_3};
    char mutex_name[80];
    typedef int (*Hook)(void*,const void*,void*,void*,void**);
    typedef int (*Lookup)(void*,const char*,void**);
    Hook hook=(Hook)resolve("MmCreateHook");
    int i;
    sprintf(mutex_name,"Local\\CrashlandsPanelVisible-%lu",GetCurrentProcessId());
    panel_mutex=CreateMutexA(NULL,FALSE,mutex_name);
    if(!panel_mutex || !hook) return 1;
    for(i=0;i<4;i++){
        void *target=NULL;
        struct {const char *name;size_t size;} label={names[i],strlen(names[i])};
        int status=((Lookup)vt[4])(interface,names[i],&target);
        if(!status && target) status=hook(module,&label,target,handlers[i],(void**)&key_original[i]);
        fprintf(log,"%s hook=%d target=%p\n",names[i],status,target);
        if((status || !target) && i<3) return 1;
    }
    return 0;
}
