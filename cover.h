#ifndef MW_COVER_H
#define MW_COVER_H
// Bounded baseline JPEG decode. Accept folder art or a JPEG embedded in an ID3 tag.
static unsigned char cover_bytes[384*1024];
static unsigned cover_pixels[144][144];
static int decode_cover(unsigned char *bytes,size_t size) {
    struct jpeg_error_mgr error;
    decoder.err=jpeg_std_error(&error);
    error.error_exit=jpeg_failure;
    if (setjmp(bad_image)) { jpeg_destroy_decompress(&decoder); return 0; }
    jpeg_create_decompress(&decoder);
    jpeg_mem_src(&decoder,bytes,size);
    jpeg_read_header(&decoder,TRUE);
    if (decoder.image_width>2048 || decoder.image_height>2048 || decoder.progressive_mode) {
        jpeg_destroy_decompress(&decoder); return 0;
    }
    decoder.out_color_space=JCS_RGB;
    decoder.scale_num=1;
    decoder.scale_denom=decoder.image_width>=1152?8:decoder.image_width>=576?4:decoder.image_width>=288?2:1;
    jpeg_start_decompress(&decoder);
    int w=decoder.output_width,h=decoder.output_height,side=w<h?w:h;
    unsigned char buf[6144],*line=buf;
    int y=0;
    while (decoder.output_scanline<decoder.output_height) {
        int n=decoder.output_scanline;
        jpeg_read_scanlines(&decoder,&line,1);
        while (y<144 && (h-side)/2+y*side/144==n) {
            for (int x=0;x<144;x++) {
                unsigned char *p=buf+3*((w-side)/2+x*side/144);
                cover_pixels[y][x]=p[0]|(p[1]<<8)|(p[2]<<16);
            }
            y++;
        }
    }
    jpeg_finish_decompress(&decoder);
    jpeg_destroy_decompress(&decoder);
    return y==144;
}
static int local_cover(const char *path,int paste) {
    static unsigned cached;
    static int valid;
    if (cached!=path_id(path)) {
        cached=path_id(path); valid=0;
        char art[540];
        snprintf(art,sizeof(art),"%.*s/cover.jpg",(int)(strrchr(path,'/')-path),path);
        FILE *fp=fopen(art,"rb");
        if (!fp) fp=fopen(path,"rb");
        if (fp) {
            size_t n=fread(cover_bytes,1,sizeof(cover_bytes),fp);
            fclose(fp);
            for (size_t i=0;i+3<n;i++) {
                if (cover_bytes[i]==255 && cover_bytes[i+1]==216 && cover_bytes[i+2]==255) {
                    valid=decode_cover(cover_bytes+i,n-i); break;
                }
            }
        }
    }
    if (paste && valid) for (int y=0;y<144;y++) for (int x=0;x<144;x++) {
        int dx=abs(x-72)-63,dy=abs(y-72)-63;
        if (dx<=0 || dy<=0 || dx*dx+dy*dy<=81) screen[55+y][18+x]=cover_pixels[y][x];
    }
    return valid;
}
#endif
