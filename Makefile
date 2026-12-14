TARGET = moodwave
OBJS = main.o sound.o
BUILD_PRX = 1
CFLAGS = -O2 -Wall -Wextra
LIBS = -ljpeg -lmpg123 -lpsppower -lpspaudio -lpsphprm -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = MoodWave PSP
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

main.o: navigation.h remote.h

main.o sound.o: sound.h

sound.o: output_pref.h

main.o: ime.h
main.o: motion.h
main.o: stick.h shelf.h cover.h

$(PSP_EBOOT): $(PSP_EBOOT_PIC1)
sound.o: mix.h
main.o: pairing.h
main.o: resume.h
main.o sound.o: notes.h
