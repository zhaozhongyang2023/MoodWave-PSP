#ifndef MW_STICK_H
#define MW_STICK_H
#include <time.h>
static unsigned positions[TRACK_LIMIT], local_started;
// Indexes refer to the scanned files, never to positions in a filtered view.
static int folders[TRACK_LIMIT+2],folder[TRACK_LIMIT],folder_count,liked[TRACK_LIMIT],rows[TRACK_LIMIT],sizes[TRACK_LIMIT+2];
static unsigned saved[TRACK_LIMIT+2],seconds[TRACK_LIMIT+2];
static int current=-1,playing_folder,scanned,offline;
static unsigned group_key(int g) {
    if (g<2) return g+1;
    char name[512];
    folder_name(songs[folders[g]],name);
    return path_id(name);
}
static void save_stick(void) {
    FILE *out=fopen("shelf.tmp","wb");
    if (!out) return;
    for (int g=0;g<folder_count;g++)
        if (saved[g]) fprintf(out,"%u %u %u\n",group_key(g),saved[g],seconds[g]);
    for (int i=0;i<count;i++)
        if (liked[i] || positions[i]) fprintf(out,"0 %u %u %d\n",path_id(songs[i]),positions[i],liked[i]);
    int error=ferror(out);
    if (fclose(out)==0 && !error) {
        remove("shelf.old");
        rename("shelf.dat","shelf.old");
        rename("shelf.tmp","shelf.dat");
    }
}
static void index_stick(void) {
    if (scanned) return;
    memset(positions,0,sizeof(positions));
    memset(seconds,0,sizeof(seconds));
    memset(saved,0,sizeof(saved));
    count=0;
    scan("ms0:/MUSIC",0);
    scanned=1;
    folder_count=2;
    char name[512],other[512];
    for (int i=0;i<count;i++) {
        if (!folder_name(songs[i],name)) continue;
        int g=2;
        for (;g<folder_count;g++) {
            folder_name(songs[folders[g]],other);
            if (!strcmp(name,other)) break;
        }
        if (g==folder_count) folders[folder_count++]=i;
        folder[i]=g;
    }
    FILE *fp=fopen("shelf.dat","rb");
    if (!fp) fp=fopen("shelf.old","rb");
    if (!fp) return;
    unsigned id,value;
    char line[96];
    while (fgets(line,sizeof(line),fp)) {
        unsigned sec=0;
        int heart=1;
        if (sscanf(line,"%u %u %u %d",&id,&value,&sec,&heart)<2) continue;
        if (!id) {
            for (int i=0;i<count;i++) if (value==path_id(songs[i])) {
                liked[i]=heart==1;
                positions[i]=sec<=86400?sec:0;
                break;
            }
        } else {
            for (int g=0;g<folder_count;g++) if (id==group_key(g) && sec && sec<=86400) { saved[g]=value; seconds[g]=sec; }
        }
    }
    fclose(fp);
}
static int belongs(int i,int g) {
    return !g || (g==1?liked[i]:folder[i]==g);
}
static int collect(int g) {
    int n=0;
    for (int i=0;i<count;i++) if (belongs(i,g)) rows[n++]=i;
    return n;
}
static void remember_file(int force) {
    if (current<0 || played_blocks<44 || elapsed_ms<1000 || local_end<0) return;
    unsigned g=playing_folder,id=path_id(songs[current]),sec=elapsed_ms/1000;
    if (!local_end && saved[g]==id && seconds[g]==sec && local_started) return;
    if (!local_started) {
        local_started=(unsigned)time(NULL);
        FILE *log=fopen("journey.dat","ab");
        if (log) {
            fprintf(log,"%u %u %u %u\n",local_started,id,group_key(g),sec);
            fclose(log);
        }
    }
    if (!force && !local_end && local_pause && seconds[g]==sec) return;
    saved[g]=id;
    seconds[g]=positions[current]=local_end?0:sec;
    save_stick();
}
static void start_file(int i,int g) {
    remember_file(1);
    local_started=0;
    current=i;
    playing_folder=g;
    sound_file(songs[i]);

}
static void advance_file(int step) {
    if (current<0 || !count) return;
    for (int n=1;n<=count;n++) {
        int i=(current+step*n+count)%count;
        if (belongs(i,playing_folder)) { start_file(i,playing_folder); return; }
    }
    local_pause=1;
    playing_folder=0;
}
static const char *filename_at(int i) {
    return strrchr(songs[i],'/')+1;
}
static void folder_label(int g,char *name) {
    if (g<2) strcpy(name,g?"本地收藏":"全部音乐");
    else folder_name(songs[folders[g]],name);
}

static void file_player(void) {
    background(local_pause || local_end<0?"rest.jpg":"spin.jpg");
    char text[520];
    snprintf(text,sizeof(text),"%s",filename_at(current));
    text[strlen(text)-4]=0;
    char *dash=strchr(text,'-');
    if (dash && dash[1]) *dash++=0;
    else dash=NULL;
    caption(117,92,292,dash?dash:text);
    if (dash) caption(117,119,292,text);
    int seconds=elapsed_ms/1000;
    snprintf(text,sizeof(text),"%02d:%02d  %s",seconds/60,seconds%60,
        local_end<0?"无法播放":liked[current]?"已收藏":"MP3");
    caption(117,145,292,text);
    if (local_cover(songs[current],0)) {
        for (int y=-17;y<=17;y++) for (int x=-17;x<=17;x++)
            if (x*x+y*y<=289 && x*x+y*y>2)
                screen[130+y][57+x]=cover_pixels[72+y*4][72+x*4];
    }
    music=!local_pause && !local_end;
    paint_focus();
}

static void stick_view(void) {
    if (file_view && current>=0) { file_player(); return; }
    index_stick();
    background("shelf.jpg");
    caption(345,11,479,offline?"离线  记忆棒":source==0?"L 正在播放 R":"L  记忆棒  R");
    entries=pack<0?folder_count:collect(pack);
    if (item>=entries) item=0;
    char text[520];
    if (pack<0) strcpy(text,"MUSIC / 文件夹");
    else folder_label(pack,text);
    caption(185,54,402,text);
    snprintf(text,sizeof(text),"%d/%d",entries?item+1:0,entries);
    caption(399,54,479,text);
    if (pack<0) {
        memset(sizes,0,sizeof(sizes));
        sizes[0]=count;
        for (int i=0;i<count;i++) {
            if (liked[i]) sizes[1]++;
            if (folder[i]) sizes[folder[i]]++;
        }
    }
    int cover=-1;
    if (pack<0) {
        int n=collect(item);
        resume_at=0;
        for (int i=0;i<n;i++) if (path_id(songs[rows[i]])==saved[item]) resume_at=i;
        if (n) cover=rows[resume_at];
        if (n && seconds[item] && path_id(songs[rows[resume_at]])==saved[item]) snprintf(text,sizeof(text),"上次第 %d 首",resume_at+1);
        else snprintf(text,sizeof(text),"%d 首音乐",n);
    } else {
        if (entries) cover=rows[item];
        strcpy(text,cover>=0 && liked[cover]?"已收藏":"方块键收藏");
    }
    if (cover>=0) local_cover(songs[cover],1);
    caption(36,206,175,text);
    if (!entries) caption(191,127,467,"这里还没有音乐");
    for (int i=item/4*4;i<entries && i<item/4*4+4;i++) {
        int y=98+i%4*36;
        if (i==item) for (int j=-16;j<=16;j++) {
            int inset=abs(j)>13?abs(j)-13:0;
            for (int x=178+inset;x<464-inset;x++)
                screen[y+j][x]=(x<181 && abs(j)<9)?0xb2d842:0x3f4121;
        }
        if (pack<0) {
            folder_label(i,text);
            caption(192,y-10,390,text);
            snprintf(text,sizeof(text),"%d 首",sizes[i]);
            caption(406,y-10,478,text);
        } else {
            int id=rows[i];
            snprintf(text,sizeof(text),"%s",filename_at(id));
            text[strlen(text)-4]=0;
            char *dash=strchr(text,'-');
            if (dash && dash[1]) *dash++=0;
            else dash=NULL;
            caption(187,y-10,215,current==id?">":liked[id]?"*":"");
            caption(211,y-10,dash?365:463,dash?dash:text);
            if (dash) caption(368,y-10,466,text);
        }
    }
    if (current>=0) {
        int t=elapsed_ms/1000;
        snprintf(text,sizeof(text),"%s%02d:%02d  %s",local_end<0?"Error ":local_pause?"II ":"",t/60,t%60,filename_at(current));
        caption(40,243,306,text);
    } else caption(40,243,306,count?"选择歌曲播放":"MUSIC 目录没有歌曲");
    present();
}
static int stick_key(unsigned k) {
    if (file_view && current>=0) {
        if (k&(PSP_CTRL_CROSS|PSP_CTRL_TRIANGLE|PSP_CTRL_SELECT)) {
            file_view=0;
            pack=playing_folder;
            int n=collect(pack);
            item=0;
            for (int i=0;i<n;i++) if (rows[i]==current) item=i;
        } else if (k&PSP_CTRL_LEFT) advance_file(-1);
        else if (k&PSP_CTRL_RIGHT) advance_file(1);
        else if (k&(PSP_CTRL_CIRCLE|PSP_CTRL_START)) {
            if (local_end<0) start_file(current,playing_folder);
            else local_pause=!local_pause;
        } else if (k&PSP_CTRL_SQUARE) {
            liked[current]^=1;
            save_stick();
        }
        return 0;
    }
    if (k&PSP_CTRL_CROSS && pack>=0 && current>=0) {
        file_view=1;
    } else if (k&(PSP_CTRL_CROSS|PSP_CTRL_SELECT)) {
        if (pack<0) return (k&PSP_CTRL_CROSS)!=0;
        item=pack; pack=-1;
    } else if (k&(PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_LEFT|PSP_CTRL_RIGHT)) {
        item=list_move(item,entries,k&PSP_CTRL_UP?-1:k&PSP_CTRL_DOWN?1:k&PSP_CTRL_LEFT?-4:4);
    } else if (k&PSP_CTRL_CIRCLE && entries) {
        if (pack<0) { pack=item; item=resume_at; }
        else {
            if (current!=rows[item] || local_end || pack!=playing_folder) {
                start_file(rows[item],pack);
                if (positions[current]) sound_seek(positions[current]);
            }
            else local_pause=0;
            file_view=1;
        }
    } else if (k&PSP_CTRL_SQUARE && pack>=0 && entries) {
        liked[rows[item]]^=1;
        save_stick();
    } else if (k&PSP_CTRL_START && current>=0) local_pause=!local_pause;
    return 0;
}
static void local_remote(unsigned key) {
    if (current<0) return;
    if (key==REWIND_10 || key==FORWARD_10) sound_seek(key==FORWARD_10?10:-10);
    else if (key==PSP_HPRM_PLAYPAUSE) local_pause=!local_pause;
    else if (key==PSP_HPRM_FORWARD || local_end==1) advance_file(1);
    else if (key==PSP_HPRM_BACK) advance_file(-1);
}
#endif
