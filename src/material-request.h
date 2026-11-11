/* Build 20483884 only. Requests are consumed after the input manager's GUI draw. */
#include <math.h>
typedef void (*BuiltinFunction)(ProbeValue*,void*,void*,int,ProbeValue*);
static BuiltinFunction instance_exists_fn;
static unsigned long request_poll;
static int grants_locked;
static DWORD character_thread;
static void *resolve_current_player(void *ui);
static int panel_visible(void);
static const char *request_recipe(void *player);
static int megagong_fish(int id);
static const char *process_quest_fish(void *self,int item,int qty);
static int collect_task_items(void *self);
static const char *process_task_item(void *self,int item,int qty);

static int scalar_result(const ProbeValue *value,double *number) {
    int kind=value->kind&0xffffff;
    if(kind==7) *number=value->value.integer;
    else if(kind==10) *number=(double)value->value.integer64;
    else if(kind==0 || kind==13) *number=value->value.real;
    else return 0;
    return *number==*number;
}
#include "progression-state.h"

static int read_quantity(GainScript script,void *self,void *other,int item,double *amount) {
    ProbeValue id={0},out={0};
    ProbeValue *args[]={&id};
    id.value.real=item;
    out.kind=5;
    script(self,other,&out,1,args);
    return scalar_result(&out,amount) && *amount>=0 && *amount<2147483637. && *amount==(int)*amount;
}

static const char *process_material(void *self,void *other,int item,int qty) {
    unsigned char *exe=(unsigned char*)GetModuleHandleW(NULL);
    GainScript gameplay=(GainScript)(exe+0x47e410), quantity=(GainScript)(exe+0x4fe920);
    ProbeValue result={0},manager={0},id={0},amount={0},zero={0};
    ProbeValue *args[]={&id,&amount,&zero};
    double active,before,after;
    if(grants_locked) return "unconfirmed";
    if(!self || !instance_exists_fn || !original_gain) return "unavailable";
    if(item<0 || (qty!=1 && qty!=10)) return "ineligible";
    result.kind=5;
    gameplay(self,other,&result,0,NULL);
    if(!scalar_result(&result,&active) || active!=1.) return "world";
    manager.value.real=574; /* OBJT o_multiplayer_manager */
    result.kind=5;
    instance_exists_fn(&result,self,other,1,&manager);
    if(!scalar_result(&result,&active) || active!=0.) return "multiplayer";
    if(megagong_fish(item))return process_quest_fish(self,item,qty);
    if(item>=10000)return process_task_item(self,item,qty);
    if(item>=4096)return "ineligible";
    if(!collect_materials(self)) return "progression_error";
    if(!unlocked_materials[item]) return "ineligible";
    /* Quantity is used to verify the transaction, including zero stock. */
    if(!read_quantity(quantity,self,other,item,&before)) return "stock";
    id.value.real=item; amount.value.real=qty; result.kind=5;
    original_gain(self,other,&result,3,args);
    if(!read_quantity(quantity,self,other,item,&after) || after!=before+qty){
        grants_locked=1;
        return "unconfirmed";
    }
    return "ok";
}

static void poll_material(void *ui,unsigned long now) {
    char filename[64],receipt[64],temp[72];
    unsigned long tick=0,token=0;
    int item=0,qty=0;
    FILE *file;
    const char *status;
    if(now-request_poll<100) return;
    request_poll=now;
    sprintf(filename,"panel-%lu.req",GetCurrentProcessId());
    file=fopen(filename,"r"); if(!file) return;
    int valid=fscanf(file,"%lu %lu %d %d",&token,&tick,&item,&qty)==4;
    fclose(file);
    if(!DeleteFileA(filename)) return;
    status="expired";
    if(valid && now-tick<=8000 && panel_visible()){
        void *player=NULL;
        if(character_thread==GetCurrentThreadId()) player=resolve_current_player(ui);
        status="world";
        if(player && item==-1 && qty==0){
            status="progression_error";
            if(collect_materials(player) && collect_task_items(player)){
                int i,ok;
                char snapshot[80],staging[90];
                sprintf(snapshot,"panel-%lu.materials",GetCurrentProcessId());
                sprintf(staging,"%s.tmp",snapshot);
                file=fopen(staging,"w");
                if(file){
                    fprintf(file,"%lu\n",token);
                    for(i=0;i<4096;i++) if(catalog_worlds[i])
                        fprintf(file,"%d %d %d %d %d %d\n",i,unlocked_types[i],unlocked_sprites[i],catalog_worlds[i],unlocked_materials[i],catalog_fish[i]);
                    ok=!ferror(file);if(fclose(file)) ok=0;
                    if(ok && MoveFileExA(staging,snapshot,MOVEFILE_REPLACE_EXISTING)) status="refreshed";
                }
            }
        }else if(player && item==-2 && qty==1) status=request_recipe(player);
        else if(player) status=process_material(player,player,item,qty);
    }
    file=fopen("MaterialPanel.log","a");
    if(file){fprintf(file,"request=%lu item=%d amount=%d status=%s\n",token,item,qty,status);fclose(file);}
    sprintf(receipt,"panel-%lu.result",GetCurrentProcessId());
    sprintf(temp,"%s.tmp",receipt);
    file=fopen(temp,"w");
    if(file){fprintf(file,"%lu %s\n",token,status);fclose(file);MoveFileExA(temp,receipt,MOVEFILE_REPLACE_EXISTING);}
}
