#include "view.h"
int printf(const char*,...); void*malloc(unsigned long); 
typedef struct F F; F*fopen(const char*,const char*); unsigned long fread(void*,unsigned long,unsigned long,F*); unsigned long fwrite(const void*,unsigned long,unsigned long,F*); int fclose(F*); int atoi(const char*);
static uint8_t in[1920*1200*3/2*1], out[576000];
/* vt in.yuv W H night neon out.nv12 : all frames */
int main(int c,char**v){int w=atoi(v[2]),h=atoi(v[3]),n=0,r=-9,l=0;F*f=fopen(v[1],"rb"),*o=fopen(v[6],"wb");view_open(atoi(v[5]));while(fread(in,1,w*h*3/2,f)==w*h*3/2){struct dcc_i420_source s={in,in+w*h,in+w*h*5/4,w,w/2,w/2,w,h,c>7};r=view_put(out,&s,atoi(v[4]));l+=r==1;fwrite(out,1,576000,o);++n;}fclose(o);printf("%d pictures, light %d, last %d\n",n,l,r);return 0;}
