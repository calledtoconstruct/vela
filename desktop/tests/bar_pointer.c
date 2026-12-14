#include "pointer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct zwlr_virtual_pointer_manager_v1 *mgr;
static void bind_manager(void *data, struct wl_registry *reg, uint32_t id, const char *name, uint32_t version){
 if (!strcmp(name,zwlr_virtual_pointer_manager_v1_interface.name)) mgr=wl_registry_bind(reg,id,&zwlr_virtual_pointer_manager_v1_interface,1);
}
static void gone(void *data, struct wl_registry *reg, uint32_t id){}
int main(void){
 const char *root=getenv("VELA_ISOLATED_DISPLAY");
 if(!root || !getenv("XDG_RUNTIME_DIR") || strcmp(root,getenv("XDG_RUNTIME_DIR")) || !strstr(root,"/vela-display-") || !getenv("WAYLAND_DISPLAY") || strchr(getenv("WAYLAND_DISPLAY"),'/'))return 2;
 struct wl_display *d=wl_display_connect(NULL); if(!d)return 3;
 struct wl_registry *r=wl_display_get_registry(d);
 const struct wl_registry_listener l={bind_manager,gone};wl_registry_add_listener(r,&l,NULL);wl_display_roundtrip(d); if(!mgr)return 4;
 struct zwlr_virtual_pointer_v1 *p=zwlr_virtual_pointer_manager_v1_create_virtual_pointer(mgr,NULL);
 unsigned x,t=0;
 while(scanf("%u",&x)==1){zwlr_virtual_pointer_v1_motion_absolute(p,++t,x,63,1280,800);zwlr_virtual_pointer_v1_frame(p);wl_display_roundtrip(d);puts("moved");fflush(stdout);}
 wl_display_disconnect(d);return 0;
}
