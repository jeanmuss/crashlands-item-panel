#define CP_ACP 0
#define CP_UTF8 65001
#define MB_ERR_INVALID_CHARS 8
__declspec(dllimport) int WINAPI MultiByteToWideChar(UINT,DWORD,const char*,int,wchar_t*,int);
__declspec(dllimport) int WINAPI WideCharToMultiByte(UINT,DWORD,const wchar_t*,int,char*,int,const char*,BOOL*);
/* Active special quest items use string identities; ordinary numeric items stay on the normal path. */
static BuiltinFunction task_destroy;
static GainScript task_query,task_quantity;
static ProbeValue task_list={0},task_values[128];
static int task_ids[128],task_count,task_has_list;
static char task_names[128][512];
static int read_task_name(ProbeValue value,char *text,size_t size){
    void *obj=NULL;char *chars=NULL;size_t i;
    if((value.kind&0xffffff)!=1)return 0;
    memcpy(&obj,&value.value,8);
    if(!copy_runtime(obj,&chars,8)||!chars)return 0;
    for(i=0;i+1<size;i++){
        if(!copy_runtime(chars+i,text+i,1))return 0;
        if(!text[i])return i>0;
        if(text[i]=='\t'||text[i]=='\r'||text[i]=='\n')text[i]=' ';
    }
    return 0;
}
static int task_identity(const char *name){
    unsigned int h=2166136261u;
    while(*name){h^=(unsigned char)*name++;h*=16777619u;}
    return 10000+(h&0x3fffffff);
}
static int collect_task_items(void *self){
    GainScript list_script=(GainScript)((unsigned char*)GetModuleHandleW(NULL)+0x4c1160);
    ProbeValue list={0},args[2]={0},out={0};double length;int i,j;
    FILE *f;
    if(task_query)list_script=task_query;
    list.kind=5;list_script(self,self,&list,0,NULL);args[0]=list;
    if(!list_number(self,progression_list_size,1,args,&length)||length<0||length>4096||length!=(int)length)return 0;
    /* Own the returned native list while cached string RValues are referenced. */
    if(task_has_list){out.kind=5;task_destroy(&out,self,self,1,&task_list);}
    task_list=list;task_has_list=1;task_count=0;
    for(i=0;i<(int)length;i++){
        ProbeValue value={0};char name[512];int id,duplicate=0;
        args[1].value.real=i;value.kind=5;progression_list_get(&value,self,self,2,args);
        if((value.kind&0xffffff)!=1)continue;
        if(!read_task_name(value,name,sizeof(name)))return 0;
        id=task_identity(name);
        for(j=0;j<task_count;j++)if(task_ids[j]==id){if(strcmp(task_names[j],name))return 0;duplicate=1;}
        if(duplicate)continue;
        if(task_count>=128)return 0;
        task_values[task_count]=value;task_ids[task_count]=id;strcpy(task_names[task_count],name);task_count++;
    }
    f=fopen("active-task-items.tsv.tmp","wb");if(!f)return 0;
    for(i=0;i<task_count;i++){
        wchar_t wide[512];char utf8[2048];
        if(!MultiByteToWideChar(CP_ACP,MB_ERR_INVALID_CHARS,task_names[i],-1,wide,512)||
           !WideCharToMultiByte(CP_UTF8,0,wide,-1,utf8,sizeof(utf8),NULL,NULL)){fclose(f);return 0;}
        fprintf(f,"%d\t%s\n",task_ids[i],utf8);
    }
    if(fclose(f))return 0;
    return MoveFileExA("active-task-items.tsv.tmp","active-task-items.tsv",MOVEFILE_REPLACE_EXISTING)!=0;
}
static const char *process_task_item(void *self,int item,int qty){
    GainScript quantity=(GainScript)((unsigned char*)GetModuleHandleW(NULL)+0x4fe920);
    ProbeValue before={0},after={0},amount={0},zero={0},out={0};
    ProbeValue *args[3];double a,b;int i;
    if(task_quantity)quantity=task_quantity;
    if(grants_locked)return "unconfirmed";
    if(qty!=1&&qty!=10)return "ineligible";
    /* Re-read active tasks before every grant; stale or completed tasks cannot be claimed. */
    if(!collect_task_items(self))return "progression_error";
    for(i=0;i<task_count;i++)if(task_ids[i]==item)break;
    if(i==task_count)return "ineligible";
    args[0]=&task_values[i];before.kind=5;quantity(self,self,&before,1,args);
    if(!scalar_result(&before,&a)||a<0)return "stock";
    amount.value.real=qty;args[1]=&amount;args[2]=&zero;out.kind=5;
    original_gain(self,self,&out,3,args);
    after.kind=5;quantity(self,self,&after,1,args);
    if(!scalar_result(&after,&b)||b!=a+qty){grants_locked=1;return "unconfirmed";}
    return "ok";
}
static int install_task_items(void *interface,void **vt){
    return ((int(*)(void*,const char*,void**))vt[4])(interface,"ds_list_destroy",(void**)&task_destroy);
}
