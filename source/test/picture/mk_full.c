/* vector map, driving with turns: raw yuv420p to stdout.  mk_map W H SCALE FRAMES FPS DARKFLAG */
#include <cairo/cairo.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double rnd(unsigned *s){*s=*s*1103515245u+12345u;return ((*s>>8)&0xffff)/65536.0;}
int main(int c,char**v){int W=atoi(v[1]),H=atoi(v[2]),N=atoi(v[4]),i,x,y;double S=atof(v[3]),fps=atof(v[5]);
 cairo_surface_t*sf=cairo_image_surface_create(CAIRO_FORMAT_RGB24,W,H);cairo_t*g=cairo_create(sf);unsigned char*Y=malloc(W*H*3/2);
 for(i=0;i<N;++i){double t=i/fps,h=0.5*sin(t*0.35),px=0,py=-t*28,k;unsigned s=7;int r;
  cairo_identity_matrix(g);cairo_set_source_rgb(g,.961,.945,.918);cairo_paint(g);
  cairo_save(g);cairo_translate(g,W/2.0,H*0.72);cairo_scale(g,S,S);cairo_rotate(g,-h);cairo_translate(g,-px,-py);
  for(r=0;r<60;++r){double ax=(rnd(&s)-.5)*1600,ay=-rnd(&s)*2400+400,w=60+rnd(&s)*160,q=60+rnd(&s)*120;int kind=(int)(rnd(&s)*3);if(kind==0)cairo_set_source_rgb(g,.78,.89,.74);else if(kind==1)cairo_set_source_rgb(g,.70,.84,.93);else cairo_set_source_rgb(g,.88,.86,.83);cairo_rectangle(g,ax,ay,w,q);cairo_fill(g);}
  for(int pass=0;pass<2;++pass){unsigned s2=99;for(r=0;r<46;++r){double a=(rnd(&s2)-.5)*1700,b=-rnd(&s2)*2500+300,d=rnd(&s2)*3.14159,l=300+rnd(&s2)*900;cairo_set_line_width(g,pass?9:12);if(pass)cairo_set_source_rgb(g,1,1,1);else cairo_set_source_rgb(g,.76,.74,.72);cairo_move_to(g,a-cos(d)*l,b-sin(d)*l);cairo_curve_to(g,a,b+40,a+30,b,a+cos(d)*l,b+sin(d)*l);cairo_stroke(g);}}
  cairo_set_source_rgb(g,.29,.09,.68);cairo_set_line_width(g,15);cairo_move_to(g,px,py);cairo_curve_to(g,px,py-120,px+60,py-160,px+110,py-240);cairo_line_to(g,px+110,py-900);cairo_stroke(g);
  {unsigned s3=5;cairo_select_font_face(g,"DejaVu Sans",0,0);cairo_set_font_size(g,13);for(r=0;r<60;++r){double a=(rnd(&s3)-.5)*1500,b=-rnd(&s3)*2400+300;cairo_set_source_rgb(g,.25,.25,.28);cairo_save(g);cairo_translate(g,a,b);cairo_rotate(g,h);cairo_show_text(g,r%2?"Strada Lunga":"Bulevardul Unirii");cairo_restore(g);}}
  cairo_restore(g);
  /* car */ cairo_save(g);cairo_translate(g,W/2.0,H*0.72);cairo_scale(g,S,S);cairo_set_source_rgba(g,.5,.5,.55,.35);cairo_arc(g,0,0,26,0,6.2832);cairo_fill(g);cairo_move_to(g,0,-17);cairo_line_to(g,14,13);cairo_line_to(g,0,6);cairo_line_to(g,-14,13);cairo_close_path(g);cairo_set_source_rgb(g,.07,.66,.66);cairo_fill_preserve(g);cairo_set_source_rgb(g,1,1,1);cairo_set_line_width(g,2.5);cairo_stroke(g);cairo_restore(g);
  /* card */ {double w=fmin(300*S*1.0,W*546.0/800),hh=44*S,x0=(W-w)/2,y0=H*52.0/480,R=16*S;cairo_new_path(g);cairo_arc(g,x0+w-R,y0+R,R,-1.5708,0);cairo_arc(g,x0+w-R,y0+hh-R,R,0,1.5708);cairo_arc(g,x0+R,y0+hh-R,R,1.5708,3.1416);cairo_arc(g,x0+R,y0+R,R,3.1416,4.7124);cairo_close_path(g);cairo_set_source_rgb(g,.055,.06,.10);cairo_fill(g);cairo_set_source_rgb(g,1,1,1);cairo_set_font_size(g,21*S);cairo_select_font_face(g,"DejaVu Sans",0,1);char b[20];sprintf(b,"%d m",940-(int)(t*20)/10*10);cairo_move_to(g,x0+68*S,y0+30*S);cairo_show_text(g,b);cairo_set_line_width(g,4.5*S);cairo_move_to(g,x0+30*S,y0+34*S);cairo_line_to(g,x0+30*S,y0+22*S);cairo_curve_to(g,x0+30*S,y0+14*S,x0+34*S,y0+14*S,x0+44*S,y0+14*S);cairo_stroke(g);cairo_move_to(g,x0+44*S,y0+6*S);cairo_line_to(g,x0+54*S,y0+14*S);cairo_line_to(g,x0+44*S,y0+22*S);cairo_fill(g);}
  cairo_surface_flush(sf);{unsigned char*d=cairo_image_surface_get_data(sf);int st=cairo_image_surface_get_stride(sf);unsigned char*u=Y+W*H,*vv=u+W*H/4;
   for(y=0;y<H;++y)for(x=0;x<W;++x){unsigned char*p=d+y*st+x*4;Y[y*W+x]=(77*p[2]+150*p[1]+29*p[0]+128)>>8;}
   for(y=0;y<H;y+=2)for(x=0;x<W;x+=2){int R=0,G=0,B=0,m;for(m=0;m<4;++m){unsigned char*p=d+(y+m/2)*st+(x+m%2)*4;B+=p[0];G+=p[1];R+=p[2];}R/=4;G/=4;B/=4;{int q=(-43*R-85*G+128*B+32768)>>8;*u++=q>255?255:q;}{int q=(128*R-107*G-21*B+32768)>>8;*vv++=q>255?255:q;}}}
  fwrite(Y,1,W*H*3/2,stdout);}
 return 0;}
