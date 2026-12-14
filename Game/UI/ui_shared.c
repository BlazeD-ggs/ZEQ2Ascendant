#include "ui_local.h"
#include "ui_remake.h"

/* Presentation only: keep canonical strings for tab identity/navigation. */
#include "../ascendant_localization.h"
const char *UI_SettingsText(const char *text) {
    return Asc_LocalizedText(text);
}

/* Temporary cold-load diagnostics: no config, passwords or chat are recorded.
 * Only slow operations, bounded to 128 records per UI VM instance. */
void UI_ProfileMenuLoad(const char *stage, const char *resource, int started) {
    static int samples;
    int elapsed;
    char line[256];
    fileHandle_t file;
    elapsed=trap_Milliseconds()-started;
    if (elapsed<50 || samples>=128 || !trap_Cvar_VariableValue("developer")) return;
    samples++;
    Com_sprintf(line,sizeof(line),"UI LOAD: %s | %.120s | %d ms\n",
        stage,resource ? resource : "",elapsed);
    Com_Printf("%s",line);
    trap_FS_FOpenFile("ui_load_profile.log",&file,FS_APPEND);
    if(file) {
        trap_FS_Write(line,strlen(line),file);
        trap_FS_FCloseFile(file);
    }
}

/* Small menu-only images; custom maps without a thumbnail keep the old path. */
void UI_MapPreviewPath(const char *map, const char *extension, char *output, int size) {
    char thumbnail[MAX_QPATH + 32];
    fileHandle_t file;
    Com_sprintf(thumbnail,sizeof(thumbnail),"interface/mapthumbs/%s.png",map);
    Q_strlwr(thumbnail);
    file=0;
    if(strlen(thumbnail)<size) trap_FS_FOpenFile(thumbnail,&file,FS_READ);
    if(file) {
        trap_FS_FCloseFile(file);
        Q_strncpyz(output,thumbnail,size);
    } else Com_sprintf(output,size,"maps/%s%s",map,extension);
}

void UI_PortraitPreviewPath(const char *icon, char *output, int size) {
    char path[192];
    const char *relative;
    fileHandle_t file;
    Q_strncpyz(output,icon,size);
    if(Q_strncmp(icon,"players/",8)) return;
    relative=icon+8;
    while(*relative=='/') relative++;
    if(strlen(relative)+25>=sizeof(path)) return;
    Com_sprintf(path,sizeof(path),"interface/portraits/%s.png",relative);
    Q_strlwr(path);
    file=0;
    if(strlen(path)<size) trap_FS_FOpenFile(path,&file,FS_READ);
    if(file) {
        trap_FS_FCloseFile(file);
        Q_strncpyz(output,path,size);
    }
}

void UI_LayoutSettings(menuframework_s *menu,int rowOffset) {
    int i,tab,width,height,dx,dy;
    menucommon_s *item;
    menutext_s *text;
    menu->horizontalSettings=qtrue;
    menu->settingsTabCount=3;
    for(i=0;i<menu->nitems;i++) {
        item=(menucommon_s*)menu->items[i];
        tab=-1;
        if(item->type==MTYPE_PTEXT) {
            text=(menutext_s*)item;
            if(!Q_stricmp(text->string,"CONTROLS")) tab=0;
            else if(!Q_stricmp(text->string,"SYSTEM")) tab=1;
            else if(!Q_stricmp(text->string,"GENERAL")) tab=2;
            else if(!Q_stricmp(text->string,"BACK")) {
                item->flags|=QMF_HIDDEN|QMF_INACTIVE;
                continue;
            }
        }
        if(tab>=0) {
            /* The full tab remains clickable even after a live language change. */
            width=112; height=item->bottom-item->top;
            item->x=160+160*tab; item->y=98;
            text->style=(text->style & ~UI_FORMATMASK)|UI_CENTER;
            item->flags &= ~(QMF_LEFT_JUSTIFY|QMF_RIGHT_JUSTIFY);
            item->flags |= QMF_CENTER_JUSTIFY;
            item->left=item->x-width/2; item->right=item->left+width;
            item->top=item->y; item->bottom=item->y+height;
            continue;
        }
        if(item->type==MTYPE_BITMAP && (item->flags & QMF_INACTIVE) && !(item->flags & QMF_HIDDEN)) {
            item->flags|=QMF_HIDDEN;
            continue;
        }
        dx=-50; dy=rowOffset;
        if(item->type==MTYPE_BITMAP) {dx=256-item->x;dy=412-item->y;}
        item->x+=dx;item->y+=dy;
        item->left+=dx;item->right+=dx;item->top+=dy;item->bottom+=dy;
    }
}

void UI_AddSettingsBack(menuframework_s *menu,menubitmap_s *button,int id,void (*callback)(void*,int)) {
    memset(button,0,sizeof(*button));
    button->generic.type=MTYPE_BITMAP;
    button->generic.name="interface/art/back_0";
    button->generic.flags=QMF_PULSEIFFOCUS;
    button->generic.x=100;button->generic.y=414;
    button->generic.id=id;button->generic.callback=callback;
    button->width=96;button->height=48;
    button->focuspic="interface/art/back_0";
    Menu_AddItem(menu,button);
}
void Menu_Common( int amount ) {
    int current;
    int x = 16;
    int y = 112;

    /* Derive this screen's backgrounds from its own items, not the last
     * submenu's global count. Reuse the neutral skin at the required width. */
    if (uis.activemenu && uis.activemenu->adaptiveSideButtons) {
        UI_MenuLogo();
        for (current=0;current<uis.activemenu->nitems;current++) {
            menucommon_s *item;
            menutext_s *text;
            float width;
            item=(menucommon_s *)uis.activemenu->items[current];
            if (item->type!=MTYPE_PTEXT || item->x>48 || item->y<100
                || (item->flags & (QMF_HIDDEN|QMF_INACTIVE))) continue;
            text=(menutext_s *)item;
            if (!text->string) continue;
            width=UI_ProportionalStringWidth(text->string)*UI_ProportionalSizeScale(text->style)+24;
            if (width<102) width=102;
            UI_DrawHandlePic(item->x-12,item->y-7,width,34,uis.menuButton1);
            item->left=item->x-12; item->right=item->left+width;
            item->top=item->y-7; item->bottom=item->top+34;
        }
        return;
    }

    /*
     * El menú principal usa menuamount = 0.
     * En ese caso no dibujar logo ni fondos antiguos.
     */
    if ( amount <= 0 ) {
        return;
    }

    current = 1;

    UI_MenuLogo();
    if(uis.activemenu && uis.activemenu->horizontalSettings) {
        vec4_t blue={0.02f,0.12f,0.28f,0.65f};
        vec4_t cyan={0.1f,0.65f,0.95f,0.55f};
        int count=uis.activemenu->settingsTabCount;
        for(current=0;current<count;current++) {
            int left=count==3 ? 104+160*current : 74+130*current;
            MR_Slate(left,92,112,25,current==uis.activemenu->settingsActiveTab);
        }
        return;
    }

    while ( current < amount + 1 ) {
        if ( current == 1 ) {
            UI_DrawHandlePic(
                x,
                y,
                124,
                34,
                uis.menuButton1
            );
        }

        if ( current == 2 ) {
            UI_DrawHandlePic(
                x,
                y,
                109,
                34,
                uis.menuButton2
            );
        }

        if ( current == 3 ) {
            UI_DrawHandlePic(
                x,
                y,
                102,
                34,
                uis.menuButton3
            );
        }

        if ( current == 4 ) {
            UI_DrawHandlePic(
                x,
                y,
                102,
                34,
                uis.menuButton4
            );
        }

        if ( current == 5 ) {
            UI_DrawHandlePic(
                x,
                y,
                109,
                34,
                uis.menuButton5
            );
        }

        if ( current == 6 ) {
            UI_DrawHandlePic(
                x,
                y,
                124,
                34,
                uis.menuButton6
            );
        }

        y += 38;
        current += 1;
    }
}
void Menu_Frame(void){
	if(uis.activemenu && uis.activemenu->horizontalSettings) {
		vec4_t cyan={0.12f,0.65f,0.95f,0.5f};
		MR_Slate(96,122,448,290,qfalse);
		UI_FillRect(112,132,30,1.2f,mrGold);
	} else UI_DrawHandlePic(147,113,367,310,uis.menuFrame);
}
void Menu_Side(void){}
