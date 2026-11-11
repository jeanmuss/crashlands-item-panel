/* Win64 PFUNC_YYGMLScript. Capture plain scalar arguments only.
   Return exactly the original result and forward all arguments unchanged. */
#include <string.h>
typedef struct { union { double real; int integer; long long integer64; } value; int flags; int kind; } ProbeValue;
typedef ProbeValue *(*GainScript)(void*,void*,ProbeValue*,int,ProbeValue**);
static GainScript original_gain;
static LONG observations;

static ProbeValue *observe_gain(void *self, void *other, ProbeValue *result,
                                int count, ProbeValue **args) {
    if (InterlockedIncrement(&observations) <= 30) {
        FILE *output = fopen("PickupTrace.log", "a");
        if (output) {
            int i;
            fprintf(output, "gain_item argc=%d", count);
            for (i=0; args && i<count && i<12; ++i) {
                ProbeValue value;
                ProbeValue *address;
                SIZE_T bytes;
                if (!ReadProcessMemory(GetCurrentProcess(), args+i, &address, sizeof(address), &bytes)
                    || !ReadProcessMemory(GetCurrentProcess(), address, &value, sizeof(value), &bytes))
                    break;
                fprintf(output, " arg%d.type=%d", i, value.kind);
                if (value.kind==0) fprintf(output, " real=%.15g", value.value.real);
                if (value.kind==7) fprintf(output, " int=%d", value.value.integer);
            }
            fputc('\n',output);
            fclose(output);
        }
    }
    return original_gain(self,other,result,count,args);
}

static int install_observer(void *module) {
    unsigned char *base=(unsigned char*)GetModuleHandleW(NULL);
    unsigned char *target=base+0x4671d0;
    const unsigned char expected[]={0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08};
    void **record=(void**)(base+0x240a3e0);
    struct { const char *data; size_t length; } name={"CrashlandsObserveGain",20};
    /* Microsoft x64 passes 16-byte string_view by indirect reference. */
    typedef int (*CreateHook)(void*,const void*,void*,void*,void**);
    CreateHook create=(CreateHook)resolve("MmCreateHook");
    name.length=strlen(name.data);
    if (!create || record[1]!=target || memcmp(target,expected,sizeof(expected))
        || strcmp((const char*)record[0],"gml_Script_gain_item")) return 1;
    return create(module,&name,target,observe_gain,(void**)&original_gain);
}
