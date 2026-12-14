#ifndef MW_SOUND_H
#define MW_SOUND_H
int connect_hub(void);
void sound_voice(const char *data,int size);
int sound_start(const char *address, const char *secret);
void sound_update(const char *state);
int sound_toggle(void);
const char *sound_status(void);
extern volatile unsigned note_pulse;
extern volatile int played_blocks;
extern volatile int local_pause, local_end, elapsed_ms;
void sound_seek(int seconds);
void sound_file(const char *path);
#endif
