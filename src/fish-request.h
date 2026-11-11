/* The quest's fish are single-slot weapons, not stackable materials. */
static GainScript fish_free_slot,fish_generate,fish_quantity;
static int megagong_fish(int id){return id==153||id==248||id==373;}
static const char *process_quest_fish(void *self,int item,int qty){
    ProbeValue id={0},slot={0},equipment={0},quality={0},one={0},out={0},before={0},after={0};
    ProbeValue *args[3];double free_slot,a,b;unsigned char *exe=(unsigned char*)GetModuleHandleW(NULL);
    GainScript free_fn=fish_free_slot?fish_free_slot:(GainScript)(exe+0x4adae0);
    GainScript gen_fn=fish_generate?fish_generate:(GainScript)(exe+0x48ec10);
    GainScript qty_fn=fish_quantity?fish_quantity:(GainScript)(exe+0x4fe920);
    if(grants_locked)return "unconfirmed";
    if(!megagong_fish(item))return "ineligible";
    if(qty!=1)return "fish_single";
    id.value.real=item;args[0]=&id;slot.kind=5;
    free_fn(self,self,&slot,1,args);
    if(!scalar_result(&slot,&free_slot)||free_slot<0||free_slot!=(int)free_slot)return "capacity";
    before.kind=5;qty_fn(self,self,&before,1,args);
    if(!scalar_result(&before,&a)||a<0)return "stock";
    quality.value.real=-1;args[1]=&quality;equipment.kind=5;
    gen_fn(self,self,&equipment,2,args);
    {double equipid;if(!scalar_result(&equipment,&equipid)||equipid<0)return "progression_error";}
    one.value.real=1;args[1]=&one;args[2]=&equipment;out.kind=5;
    original_gain(self,self,&out,3,args);
    after.kind=5;qty_fn(self,self,&after,1,args);
    if(!scalar_result(&after,&b)||b!=a+1){grants_locked=1;return "unconfirmed";}
    return "ok";
}
