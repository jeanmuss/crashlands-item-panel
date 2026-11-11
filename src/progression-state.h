#include "progression-tables.h"
static void *progression_global;
static GainScript progression_known;
static BuiltinFunction progression_map_exists,progression_map_get;
static BuiltinFunction progression_list_size,progression_list_get;
static unsigned char unlocked_materials[4096];
static int unlocked_types[4096],unlocked_sprites[4096],catalog_worlds[4096],catalog_fish[4096];
static int source_allowed,source_world,source_fish;
static int progression_failure(const char *stage,int source,int kind){
    FILE *log=fopen("MaterialPanel.log","a");
    if(log){fprintf(log,"PROGRESSION_READ_ERROR stage=%s source=%d kind=%d\n",stage,source,kind);fclose(log);}
    return 0;
}

static int copy_runtime(const void *address,void *destination,size_t length){
    SIZE_T copied=0;
    return address && ReadProcessMemory(GetCurrentProcess(),address,destination,length,&copied) && copied==length;
}
static int array_member(ProbeValue array,int index,ProbeValue *out){
    unsigned char *object=NULL;
    ProbeValue *values=NULL;
    int length;
    if((array.kind&0xffffff)!=2 || index<0) return 0;
    memcpy(&object,&array.value,sizeof(object));
    if(!object) return 0;
    if(!copy_runtime(object+0x24,&length,sizeof(length)) || length<0 || length>100000 || index>=length) return 0;
    if(!copy_runtime(object+8,&values,sizeof(values))) return 0;
    return copy_runtime(values+index,out,sizeof(*out));
}
static int progression_value(unsigned long variable,ProbeValue *out){
    typedef ProbeValue *(*Getter)(void*,int);
    void **vt;
    int id;
    if(!progression_global) return 0;
    vt=*(void***)progression_global;
    memcpy(&id,(unsigned char*)GetModuleHandleW(NULL)+variable,sizeof(id));
    return copy_runtime(((Getter)vt[1])(progression_global,id),out,sizeof(*out));
}
static int list_number(void *self,BuiltinFunction fn,int count,ProbeValue *args,double *number){
    ProbeValue out={0};out.kind=5;
    fn(&out,self,self,count,args);
    return scalar_result(&out,number);
}
static int pickup_registered(int id);
static const int creature_products[]={114,115,133,132,137,181,255,273,229,225,222,252,441,434,459,444,464,466,457};
/* finish_station_build maps processing token 493 to these three outputs. */
static const int slurry_products[]={495,496,497};
static int requested_product(int id){
    int k;if(id==108 || id==392 || id==662)return 1;
    for(k=0;k<sizeof(slurry_products)/sizeof(*slurry_products);k++)if(id==slurry_products[k])return 1;
    for(k=0;k<sizeof(creature_products)/sizeof(*creature_products);k++)if(id==creature_products[k])return 1;
    return 0;
}

static int allow_natural_item(void *self,ProbeValue info,ProbeValue recipes,int item){
    ProbeValue row,type,limit,sprite,lookup[2]={0};
    double category,capacity,crafted,icon;
    if(item<0 || item>=4096 || !array_member(info,item,&row)) return 1;
    if(!array_member(row,3,&type) || !array_member(row,4,&limit)) return 1;
    if(!scalar_result(&type,&category) || !scalar_result(&limit,&capacity)) return 0;
    /* Type 26 also contains non-pickup resource nodes. Only audited directly collectible resources
       (Splinter / Hard Core) may be granted as ground objects. */
    if((category!=10 && category!=11 && category!=32 &&
        !(category==26 && (item==217 || item==375))) || capacity!=-1) return 1;
    if(category==32 && (item<616 || item>634)) return 1;
    lookup[0]=recipes;lookup[1].value.real=item;
    if(!list_number(self,progression_map_exists,2,lookup,&crafted)) return 0;
    if(crafted!=0 && !requested_product(item)) return 1;
    if(!array_member(row,6,&sprite)) return 0;
    if((sprite.kind&0xffffff)==15) icon=sprite.value.integer&0xffffff;
    else if(!scalar_result(&sprite,&icon)) return 0;
    if(icon>=16777216 && icon<16842752) icon-=16777216;
    if(icon<0 || icon>65535 || icon!=(int)icon) return 0;
    catalog_worlds[item]|=1<<source_world;
    catalog_fish[item]|=source_fish;
    if(source_allowed){
        int permitted=!pickup_registered(item),k;
        if(!permitted) for(k=0;k<sizeof(progression_sources)/sizeof(*progression_sources);k++){
            ProbeValue id={0},known={0};ProbeValue *args[]={&id};double visible;
            if(progression_sources[k].creature || progression_sources[k].source!=item) continue;
            id.value.real=progression_sources[k].compendium;known.kind=5;
            progression_known(self,self,&known,1,args);
            if(!scalar_result(&known,&visible)) return 0;
            if(visible==1) permitted=1;
        }
        if(permitted) unlocked_materials[item]=1;
    }
    unlocked_types[item]=(int)category;unlocked_sprites[item]=(int)icon;
    return 1;
}
/* Read only equipped tool IDs and their native tier/type maps. */
static int source_capable(void *self,int index,int world){
    ProbeValue equipped,types,tiers,value,args[2]={0};
    double id,type,tier,exists;
    int n,max_tier[4]={0,0,0,0};
    int required=progression_sources[index].tool;
    if(progression_sources[index].world>world) return 0;
    if(progression_sources[index].creature) return 1;
    if(required==5) return 1; /* native hand interaction */
    if(!progression_value(VAR_EQUIPINV,&equipped) || !progression_value(VAR_TOOLTYPES,&types) ||
       !progression_value(VAR_TOOLTIERS,&tiers)) return 0;
    for(n=0;n<64 && array_member(equipped,n,&value);n++){
        if(!scalar_result(&value,&id) || id<0) continue;
        args[0]=types;args[1].value.real=id;
        if(!list_number(self,progression_map_exists,2,args,&exists) || !exists) continue;
        if(!list_number(self,progression_map_get,2,args,&type) || type<0 || type>3 || type!=(int)type) continue;
        args[0]=tiers;
        if(!list_number(self,progression_map_get,2,args,&tier)) continue;
        if(tier>max_tier[(int)type]) max_tier[(int)type]=(int)tier;
        if(type==required && tier>=progression_sources[index].tier) return 1;
    }
    /* Conservative ceiling for inherited classes not statically resolved:
       require the complete harvesting tool set for the source world. */
    if(required<0){
        int w=progression_sources[index].world;
        const int saw[]={2,4,5},pick[]={2,3,5},trowel[]={0,2,4};
        return max_tier[0]>=saw[w] && max_tier[1]>=pick[w] && max_tier[3]>=trowel[w];
    }
    return 0;
}
static int pickup_registered(int id){
    return id==374 || id==35 || id==127 || id==11 || id==154 || id==19 || id==209 || id==217;
}
/* Audited check_legendary_component_drop calls, separate from ordinary tables.
   Only repeatable/unlimited material types qualify; weapon 830 and finite 843 excluded. */
static const struct {int source,creature,item;} legendary_materials[]={
 {3,1,109},{12,0,831},{219,0,832},{102,0,833},
 {8,1,836},{211,0,838},{15,1,840}
};
static int collect_legendary_material(void *self,ProbeValue info,ProbeValue recipes,int index){
    int k,j;
    for(k=0;k<sizeof(legendary_materials)/sizeof(*legendary_materials);k++){
        ProbeValue nodrop,args[2]={0};double length,item;
        int saved=source_allowed,blocked=0;
        if(progression_sources[index].source!=legendary_materials[k].source ||
           progression_sources[index].creature!=legendary_materials[k].creature) continue;
        if(!progression_value(VAR_LEGENDARY_NODROP,&nodrop)) return 0;
        args[0]=nodrop;
        if(!list_number(self,progression_list_size,1,args,&length) ||
           length<0 || length>4096 || length!=(int)length) return 0;
        for(j=0;j<(int)length;j++){
            args[1].value.real=j;
            if(!list_number(self,progression_list_get,2,args,&item)) return 0;
            if(item==legendary_materials[k].item) blocked=1;
        }
        source_allowed=saved && !blocked;
        if(!allow_natural_item(self,info,recipes,legendary_materials[k].item)){
            source_allowed=saved;return 0;
        }
        source_allowed=saved;
    }
    return 1;
}
/* Read-only source report from the currently loaded save. */
static void export_recipe_routes(void *self){
    ProbeValue recipes,maps[2];int i;FILE *f;
    if(!progression_value(VAR_RECIPE_INFO,&recipes) ||
       !progression_value(VAR_ITEM_RECIPE_DROPS,&maps[0]) ||
       !progression_value(VAR_CREATURE_RECIPE_DROPS,&maps[1]))return;
    f=fopen("current-unlearned-recipe-routes.tsv.tmp","w");if(!f)return;
    fprintf(f,"world\trecipe\titem\tsource_kind\tsource\tcompendium\n");
    for(i=0;i<sizeof(progression_sources)/sizeof(*progression_sources);i++){
        ProbeValue args[2]={0},list={0};double exists,length;int j;
        if(progression_sources[i].world>1)continue;
        args[0]=maps[progression_sources[i].creature];args[1].value.real=progression_sources[i].source;
        if(!list_number(self,progression_map_exists,2,args,&exists)||!exists)continue;
        progression_map_get(&list,self,self,2,args);args[0]=list;
        if(!list_number(self,progression_list_size,1,args,&length)||length<0||length>4096||length!=(int)length)continue;
        for(j=0;j<(int)length;j++){
            ProbeValue row,learned,output;double id,known,item;
            args[1].value.real=j;
            if(!list_number(self,progression_list_get,2,args,&id)||id<0||id>=4096||id!=(int)id ||
               !array_member(recipes,(int)id,&row)||!array_member(row,3,&learned)||
               !scalar_result(&learned,&known)||known!=0||
               !array_member(row,0,&output)||!scalar_result(&output,&item))continue;
            fprintf(f,"%d\t%d\t%d\t%s\t%d\t%d\n",progression_sources[i].world+1,(int)id,(int)item,
                progression_sources[i].creature?"creature":"gathering",progression_sources[i].source,progression_sources[i].compendium);
        }
    }
    fclose(f);MoveFileExA("current-unlearned-recipe-routes.tsv.tmp","current-unlearned-recipe-routes.tsv",MOVEFILE_REPLACE_EXISTING);
}
static int collect_materials(void *self){
    ProbeValue compendium,recipes,maps[2],info,biome,creatures;
    double current_world;
    size_t i;
    memset(unlocked_materials,0,sizeof(unlocked_materials));
    memset(catalog_worlds,0,sizeof(catalog_worlds));
    memset(catalog_fish,0,sizeof(catalog_fish));
    if(!progression_value(VAR_CURRENT_BIOME,&biome) || !scalar_result(&biome,&current_world) || current_world<0 || current_world>2) return progression_failure("biome",-1,-1);
    if(!progression_value(VAR_CRINFO,&creatures) || (creatures.kind&0xffffff)!=2 ||
       !progression_value(VAR_ITEMINFO,&info) ||
       !progression_value(VAR_COMPENDIUM,&compendium) ||
       !progression_value(VAR_ITEM_RECIPES,&recipes) ||
       !progression_value(VAR_ITEMDROPS,&maps[0]) ||
       !progression_value(VAR_CREATUREDROPS,&maps[1])) return progression_failure("globals",-1,-1);
    {
        FILE *log=fopen("MaterialPanel.log","a");
        if(log){
            fprintf(log,"PROGRESSION_TYPES compendium=%d recipes=%d itemdrops=%d creaturedrops=%d\n",
                compendium.kind,recipes.kind,maps[0].kind,maps[1].kind);
            fclose(log);
        }
    }
    if((info.kind&0xffffff)!=2) return progression_failure("iteminfo",-1,info.kind);
    if((compendium.kind&0xffffff)!=2)
        return progression_failure("tables",-1,compendium.kind);
    for(i=0;i<sizeof(progression_sources)/sizeof(*progression_sources);i++){
        ProbeValue row,id={0},known={0},args[2]={0},list={0};
        ProbeValue *script_args[]={&id};
        double visible,exists,length;
        int j,stride=progression_sources[i].creature ? 3 : 2;
        if(!array_member(compendium,progression_sources[i].compendium,&row) || (row.kind&0xffffff)!=2) continue;
        id.value.real=progression_sources[i].compendium;known.kind=5;
        progression_known(self,self,&known,1,script_args);
        if(!scalar_result(&known,&visible)) return progression_failure("known",progression_sources[i].compendium,known.kind);
        source_world=progression_sources[i].world;
        source_fish=!progression_sources[i].creature && (progression_sources[i].source==146 || progression_sources[i].source==257 || progression_sources[i].source==368);
        source_allowed=source_world<=current_world && (visible==1 || (!pickup_registered(progression_sources[i].source) && source_capable(self,(int)i,(int)current_world)));
        if(!collect_legendary_material(self,info,recipes,(int)i))
            return progression_failure("legendary_material",progression_sources[i].source,-1);
        /* check_for_egg_drop uses CRINFO[species][30], independently of
           CREATUREDROPS. Only the nineteen ordinary compendium species apply. */
        if(progression_sources[i].creature){
            ProbeValue creature,egg,eggrow,eggtype;double number,category;
            if(!array_member(creatures,progression_sources[i].source,&creature) ||
               !array_member(creature,30,&egg) || !scalar_result(&egg,&number))
                return progression_failure("egg_source",progression_sources[i].source,-1);
            if(number>=616 && number<=634 && number==(int)number){
                if(!array_member(info,(int)number,&eggrow) || !array_member(eggrow,3,&eggtype) ||
                   !scalar_result(&eggtype,&category) || category!=32)
                    return progression_failure("egg_type",(int)number,-1);
                if(!allow_natural_item(self,info,recipes,(int)number))
                    return progression_failure("egg_item",(int)number,-1);
            }
        }
        if(!progression_sources[i].creature &&
           !allow_natural_item(self,info,recipes,progression_sources[i].source))
            return progression_failure("gatherable",progression_sources[i].compendium,-1);
        args[0]=maps[progression_sources[i].creature];
        args[1].value.real=progression_sources[i].source;
        if(!list_number(self,progression_map_exists,2,args,&exists)) return progression_failure("map_exists",progression_sources[i].compendium,args[0].kind);
        if(!exists) continue;
        list.kind=5;progression_map_get(&list,self,self,2,args);
        args[0]=list;
        if(!list_number(self,progression_list_size,1,args,&length) || length<0 || length>4096 || (int)length!=length || (int)length%stride)
            return progression_failure("drop_list",progression_sources[i].compendium,list.kind);
        for(j=0;j+stride<=(int)length;j+=stride){
            double item,weight;
            args[1].value.real=j;
            if(!list_number(self,progression_list_get,2,args,&item)) return progression_failure("drop_item",progression_sources[i].compendium,-1);
            args[1].value.real=j+stride-1;
            if(!list_number(self,progression_list_get,2,args,&weight)) return progression_failure("drop_weight",progression_sources[i].compendium,-1);
            if(item<0 || item>=4096 || item!=(int)item || weight<=0) continue;
            if(!allow_natural_item(self,info,recipes,(int)item))
                return progression_failure("natural_item",(int)item,-1);
        }
    }
    {
        int k;
        for(k=0;k<sizeof(creature_products)/sizeof(*creature_products);k++){
            source_world=k<6?0:k<12?1:2;source_fish=0;source_allowed=1;
            if(!allow_natural_item(self,info,recipes,creature_products[k]))return progression_failure("creature_product",k,-1);
        }
        source_world=2;source_fish=0;source_allowed=1;
        for(k=0;k<sizeof(slurry_products)/sizeof(*slurry_products);k++){
            if(!allow_natural_item(self,info,recipes,slurry_products[k]))
                return progression_failure("slurry_product",slurry_products[k],-1);
        }
        source_allowed=1;source_fish=0;
        for(k=0;k<3;k++){source_world=k;if(!allow_natural_item(self,info,recipes,108))return progression_failure("juice",108,-1);}
    }
    {
        const int additions[]={392,662};int k;
        source_world=2;source_fish=0;source_allowed=1;
        for(k=0;k<2;k++)if(!allow_natural_item(self,info,recipes,additions[k]))return progression_failure("world3_extra",additions[k],-1);
        for(k=0;k<3;k++){
            int id=k==0?153:k==1?248:373;ProbeValue row,type,limit,sprite;double t,c,icon;
            if(!array_member(info,id,&row)||!array_member(row,3,&type)||!array_member(row,4,&limit)||!array_member(row,6,&sprite)||
               !scalar_result(&type,&t)||!scalar_result(&limit,&c)||t!=4||c!=1)return progression_failure("quest_fish",id,-1);
            if((sprite.kind&0xffffff)==15)icon=sprite.value.integer&0xffffff;
            else if(!scalar_result(&sprite,&icon))return progression_failure("fish_icon",id,-1);
            if(icon>=16777216 && icon<16842752)icon-=16777216;
            if(icon<0||icon>65535||icon!=(int)icon)return progression_failure("fish_icon",id,-1);
            catalog_worlds[id]|=1<<k;catalog_fish[id]=1;unlocked_materials[id]=1;
            unlocked_types[id]=4;unlocked_sprites[id]=(int)icon;
        }
    }
    {
        int count=0;
        FILE *log;
        for(i=0;i<sizeof(unlocked_materials);i++) if(unlocked_materials[i]) count++;
        log=fopen("MaterialPanel.log","a");
        if(log){fprintf(log,"PROGRESSION_MATERIALS eligible=%d\n",count);fclose(log);}
    }
    export_recipe_routes(self);
    return 1;
}
static int install_progression(void *interface,void **vt){
    typedef int (*Lookup)(void*,const char*,void**);
    Lookup lookup=(Lookup)vt[4];
    progression_known=(GainScript)((unsigned char*)GetModuleHandleW(NULL)+0x2fd4d0);
    if(((int(*)(void*,void**))vt[5])(interface,&progression_global) || !progression_global) return 1;
    return lookup(interface,"ds_map_exists",(void**)&progression_map_exists) ||
        lookup(interface,"ds_map_find_value",(void**)&progression_map_get) ||
        lookup(interface,"ds_list_size",(void**)&progression_list_size) ||
        lookup(interface,"ds_list_find_value",(void**)&progression_list_get);
}
