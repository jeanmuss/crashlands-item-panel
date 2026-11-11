/* Aurie 2.0.2 ProcessorContext64, through RAX. */
typedef struct {
    unsigned char xmm[256];
    unsigned long long flags,r15,r14,r13,r12,r11,r10,r9,r8,di,si,dx,cx,bx,ax,bp;
} SpeedContext;
static ProbeValue scaled_base;
static unsigned long last_poll;
static int percent=100, reported_percent;
static double reported_base;

static void scale_character_base(SpeedContext *context) {
    ProbeValue *base=(ProbeValue *)context->ax;
    unsigned long now=GetTickCount();
    character_thread=GetCurrentThreadId();
    double value;
    if (!base || (base->kind!=0 && base->kind!=7)) return;
    value=base->kind==0 ? base->value.real : base->value.integer;
    if (!(value>0 && value<10000)) return;
    if (now-last_poll>=250) {
        int setting=GetPrivateProfileIntA("Player","SpeedPercent",100,".\\CrashlandsPanel.ini");
        percent=(setting==200 || setting==400) ? setting : 100;
        last_poll=now;
    }
    if (percent!=reported_percent || value!=reported_base) {
        FILE *log=fopen("PlayerSpeed.log","a");
        if (log) {
            fprintf(log,"time=%lu base=%.5g percent=%d target=%.5g\n",now,value,percent,value*percent/100.);
            fclose(log);
        }
        reported_percent=percent;
        reported_base=value;
    }
    if (percent==100) return;
    scaled_base=*base;
    scaled_base.kind=0;
    scaled_base.value.real=value*percent/100.;
    context->ax=(unsigned long long)&scaled_base;
}

static int install_speed(void *module) {
    unsigned char *base=(unsigned char*)GetModuleHandleW(NULL);
    unsigned char *site=base+0xebdab2;
    const unsigned char signature[]={0xe8,0xbe,0x3a,0x1d,0xff,0x48,0x8b,0xd8,0x8b,0x15};
    struct {const char *text; size_t length;} name={"CrashlandsPlayerBaseSpeed",0};
    typedef int (*MidHook)(void*,const void*,void*,void(*)(SpeedContext*));
    MidHook hook=(MidHook)resolve("MmCreateMidfunctionHook");
    name.length=strlen(name.text);
    if (!hook || memcmp(site-5,signature,sizeof(signature))) return 1;
    return hook(module,&name,site,scale_character_base);
}
