/* Crashlands panel plugin, build 20483884, YYToolkit 5 x64.
 * Aurie C++ path references remain opaque on this ABI boundary. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
typedef int (*Entry)(void*,const void*);
static void* (*resolve)(const char*);
#include "observe-pickup.h"
#include "material-request.h"
#include "gui-dispatch.h"
#include "panel-input.h"
#include "player-speed.h"
#include "map-radius.h"
#include "task-request.h"
#include "fish-request.h"
#include "recipe-request.h"
__declspec(dllexport) int __AurieFrameworkInit(void* initial,void* (*resolver)(const char*),Entry entry,const void* path,void* self){
 if(!resolve)resolve=resolver;
 return entry?entry(self,path):0;
}
__declspec(dllexport) unsigned char __AurieIsDebugBuild(void){return 0;}
__declspec(dllexport) int ModuleInitialize(void* self,const void* path){
 const char* names[]={"gain_item","gml_Script_gain_item","get_free_slot_for_item","get_stackable_slot_for_item","can_item_go_into_slot","itemid_name","get_item_name","itemid_quality","init_item_info","pause_game","keyboard_check_pressed","variable_global_get","ds_map_find_value","sprite_get_name"};
 void* iface=0; void** vt; short major=0,minor=0,patch=0; int status,i; FILE* log=fopen("CrashlandsProbe.log","w");
 int (*get_interface)(const char*,void**);
 if(!log)return 1;
 fprintf(log,"Crashlands item panel: inventory, player speed and keyboard hooks\n");fflush(log);
 if(!resolve){fprintf(log,"No framework resolver\n");fclose(log);return 1;}
 get_interface=(int(*)(const char*,void**))resolve("ObGetInterface");
 if(!get_interface){fprintf(log,"No ObGetInterface\n");fclose(log);return 1;}
 status=get_interface("YYTK_ZeusMain",&iface);
 fprintf(log,"Interface status=%d pointer=%p\n",status,iface);fflush(log);
 if(status||!iface){fclose(log);return 1;}
 vt=*(void***)iface;
 ((void(*)(void*,short*,short*,short*))vt[2])(iface,&major,&minor,&patch);
 fprintf(log,"Version=%d.%d.%d\n",major,minor,patch);fflush(log);
 if(major!=5){fprintf(log,"Unsupported interface version\n");fclose(log);return 1;}
 ((int(*)(void*,const char*,void**))vt[4])(iface,"instance_exists",(void**)&instance_exists_fn);
 for(i=0;i<sizeof(names)/sizeof(names[0]);i++){
  int index=-1,s1,s2;void* pointer=0;
  s1=((int(*)(void*,const char*,int*))vt[3])(iface,names[i],&index);
  s2=((int(*)(void*,const char*,void**))vt[4])(iface,names[i],&pointer);
  fprintf(log,"%s indexStatus=%d index=%d pointerStatus=%d pointer=%p\n",names[i],s1,index,s2,pointer);fflush(log);
 }
 {void* global=0;status=((int(*)(void*,void**))vt[5])(iface,&global);fprintf(log,"Global status=%d pointer=%p\n",status,global);}
 status=install_observer(self);
 fprintf(log,"Pickup observer status=%d\n",status);
 if(!status) status=install_speed(self);
 fprintf(log,"Player movement hook status=%d\n",status);
 if(!status) status=install_keyboard(self,iface,vt,log);
 if(!status) status=install_gui_dispatch(self,iface,vt);
 if(!status) status=install_progression(iface,vt);
 if(!status) status=install_task_items(iface,vt);
 if(!status) status=install_recipe_request(self);
 if(!status) status=install_map_radius(self);
 fprintf(log,"Panel initialization final status=%d\n",status);
 fclose(log);return status;
}
