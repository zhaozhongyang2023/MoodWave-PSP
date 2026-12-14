#ifndef MW_RESUME_H
#define MW_RESUME_H
// The first request after resume is always a fresh read. Never replay a POST.
static void wake_terminal(const char **action,char *revision,char *frame,int local,int profile) {
    *action=NULL;
    revision[0]=frame[0]=0;
    if (!local) sound_update("");
    int wifi=0;
    if (!sceNetApctlGetState(&wifi) && !wifi) sceNetApctlConnect(profile);
}
#endif
