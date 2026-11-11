/* Only synchronous panel calls bypass random misses and source discovery.
   Current biome and native per-recipe progression filters remain enforced. */
static int recipe_request_active,recipe_emitted;
static GainScript original_fling;
/* Override only the synchronous panel call; preserve natural drop cooldown. */
static int panel_recipe_drop(GainScript drop,void *player,ProbeValue *out,ProbeValue **args){
    typedef ProbeValue *(*Getter)(void*,int);
    ProbeValue *slot,saved,zero={0};
    void **vt;int id;double value;
    if(!progression_global) return 0;
    vt=*(void***)progression_global;
    memcpy(&id,(unsigned char*)GetModuleHandleW(NULL)+VAR_RECIPEDROP_COOLDOWN,sizeof(id));
    slot=((Getter)vt[1])(progression_global,id);
    if(!copy_runtime(slot,&saved,sizeof(saved)) || !scalar_result(&saved,&value)) return 0;
    *slot=zero;
    recipe_request_active=1;
    drop(player,player,out,2,args);
    recipe_request_active=0;
    *slot=saved;
    return 1;
}
static int ordinary_recipe_source(ProbeValue info,int index){
    ProbeValue row,type;
    double category;
    int source=progression_sources[index].source;
    /* CN[0..18] are the nineteen species in this build's compendium.
       Elite tier belongs to the same species; named boss objects use other routes. */
    if(progression_sources[index].creature) return source>=0 && source<=18;
    /* Item sources are the audited compendium gathering nodes, never arbitrary
       keys from ITEM_RECIPE_DROPS (which would also admit non-gathering routes). */
    if(!array_member(info,source,&row) || !array_member(row,3,&type) ||
       !scalar_result(&type,&category)) return 0;
    return category==10 || category==11 || category==26;
}
static void accept_recipe_roll(SpeedContext *context){
    ProbeValue chance;
    double value;
    if(!recipe_request_active || character_thread!=GetCurrentThreadId()) return;
    if(copy_runtime((void*)(context->bp+0x50),&chance,sizeof(chance)) &&
       scalar_result(&chance,&value) && value>0)
        context->si=(context->si&~255ULL)|1;
}
static ProbeValue *observe_recipe_fling(void *self,void *other,ProbeValue *out,int count,ProbeValue **args){
    ProbeValue *result=original_fling(self,other,out,count,args);
    if(recipe_request_active && character_thread==GetCurrentThreadId()) recipe_emitted=1;
    return result;
}
static void accept_recipe_entry_roll(SpeedContext *context){
    if(recipe_request_active && character_thread==GetCurrentThreadId())
        context->si=(context->si&~255ULL)|1;
}
static int recipe_source_in_world(ProbeValue info,int index,int world){
    return progression_sources[index].world==world && ordinary_recipe_source(info,index);
}
static const char *request_recipe(void *player){
    ProbeValue maps[2],disabled,cooldown,compendium,recipes,info;
    double flag,wait,world;
    ProbeValue biome;
    int order[sizeof(progression_sources)/sizeof(*progression_sources)];
    int count=0,i,total=0,unlearned=0;
    GainScript drop=(GainScript)((unsigned char*)GetModuleHandleW(NULL)+0x2ae280);
    GainScript gameplay=(GainScript)((unsigned char*)GetModuleHandleW(NULL)+0x47e410);
    ProbeValue active={0};
    active.kind=5;gameplay(player,player,&active,0,NULL);
    if(!scalar_result(&active,&flag) || flag!=1) return "world";
    if(!progression_value(VAR_CURRENT_BIOME,&biome) || !scalar_result(&biome,&world) ||
       world<0 || world>2 || world!=(int)world ||
       !progression_value(VAR_ITEMINFO,&info) ||
       !progression_value(VAR_ITEM_RECIPE_DROPS,&maps[0]) ||
       !progression_value(VAR_CREATURE_RECIPE_DROPS,&maps[1]) ||
       !progression_value(VAR_RECIPE_INFO,&recipes) ||
       !progression_value(VAR_RECIPEDROPS_DISABLED,&disabled) ||
       !progression_value(VAR_RECIPEDROP_COOLDOWN,&cooldown) ||
       !scalar_result(&disabled,&flag) || !scalar_result(&cooldown,&wait)) return "progression_error";
    if((info.kind&0xffffff)!=2) return "progression_error";
    if(flag!=0) return "recipe_disabled";
    {
        ProbeValue args[2]={0},out={0};double present;int id;void *pickup=NULL;
        args[0].value.real=580;out.kind=5;instance_exists_fn(&out,player,player,1,args);
        if(!scalar_result(&out,&present))return "progression_error";
        if(present!=0)return "recipe_animation";
        args[0].value.real=650;out.kind=5;instance_exists_fn(&out,player,player,1,args);
        if(!scalar_result(&out,&present))return "progression_error";
        if(present!=0){
            out.kind=5;find_instance(&out,player,player,2,args);
            if(!lookup_character_id(out,&id)||get_instance_object(gui_interface,id,&pickup)||!pickup)return "progression_error";
            /* Same click event as the native recipe pickup: target it for collection. */
            ((GuiEvent)((unsigned char*)GetModuleHandleW(NULL)+0x13aaba0))(pickup,player);
            return "recipe_existing";
        }
    }
    for(i=0;i<sizeof(progression_sources)/sizeof(*progression_sources);i++){
        if(!recipe_source_in_world(info,i,(int)world)) continue;
        {
            ProbeValue lookup[2]={0},list={0};
            double exists,length;
            int j;
            order[count++]=i;
            lookup[0]=maps[progression_sources[i].creature];
            lookup[1].value.real=progression_sources[i].source;
            if(!list_number(player,progression_map_exists,2,lookup,&exists)) return "progression_error";
            if(!exists) continue;
            list.kind=5;progression_map_get(&list,player,player,2,lookup);
            lookup[0]=list;
            if(!list_number(player,progression_list_size,1,lookup,&length) || length<0 || length>4096 || (int)length!=length) return "progression_error";
            for(j=0;j<(int)length;j++){
                ProbeValue recipe,learned;
                double item,value;
                lookup[1].value.real=j;
                if(!list_number(player,progression_list_get,2,lookup,&item) ||
                   item<0 || item>=4096 || (int)item!=item ||
                   !array_member(recipes,(int)item,&recipe) ||
                   !array_member(recipe,3,&learned) ||
                   !scalar_result(&learned,&value)) return "progression_error";
                total++;
                if(value==0) unlearned++;
            }
        }
    }
    {FILE *log=fopen("MaterialPanel.log","a");
     if(log){fprintf(log,"RECIPE_WORLD_POOL world=%d sources=%d entries=%d unlearned=%d (before native technology/quest filters)\n",(int)world,count,total,unlearned);fclose(log);}}
    if(total>0 && unlearned==0) return "recipe_complete";
    for(i=count-1;i>0;i--){
        int other=rand()%(i+1),temp=order[i];order[i]=order[other];order[other]=temp;
    }
    recipe_emitted=0;
    for(i=0;i<count && !recipe_emitted;i++){
        int source=order[i];
        ProbeValue id={0},out={0};
        ProbeValue *args[]={&maps[progression_sources[source].creature],&id};
        id.value.real=progression_sources[source].source;out.kind=5;
        if(!panel_recipe_drop(drop,player,&out,args)) return "progression_error";
    }
    return recipe_emitted ? "recipe_ground" : "recipe_none";
}
static int install_recipe_request(void *module){
    typedef int (*Hook)(void*,const void*,void*,void*,void**);
    typedef int (*MidHook)(void*,const void*,void*,void(*)(SpeedContext*));
    Hook hook=(Hook)resolve("MmCreateHook");
    MidHook mid=(MidHook)resolve("MmCreateMidfunctionHook");
    unsigned char *exe=(unsigned char*)GetModuleHandleW(NULL);
    const unsigned char entry[]={0x40,0x84,0xf6,0x0f,0x84,0xef,0x28,0x00,0x00};
    const unsigned char roll[]={0x40,0x84,0xf6,0x41,0xbe,0,0,0,0,0x0f,0x84,0x3c,0xf6,0xff,0xff};
    const unsigned char fling[]={0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08,0x55};
    struct {const char *data;size_t length;} name={"CrashlandsRecipeFling",20},rollname={"CrashlandsRecipeRoll",19};
    if(!hook || !mid || memcmp(exe+0x2aecdd,entry,sizeof(entry)) || memcmp(exe+0x2b09ad,roll,sizeof(roll)) || memcmp(exe+0x45b850,fling,sizeof(fling))) return 1;
    srand(GetTickCount()^GetCurrentProcessId());
    if(hook(module,&name,exe+0x45b850,observe_recipe_fling,(void**)&original_fling)) return 1;
    if(mid(module,&rollname,exe+0x2b09ad,accept_recipe_roll)) return 1;
    {struct {const char *data;size_t length;} entryname={"CrashlandsRecipeEntry",20};
     return mid(module,&entryname,exe+0x2aecdd,accept_recipe_entry_roll); }
}
