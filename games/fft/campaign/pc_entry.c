// A separate process releases all old archive pointers before the next chapter.
#define main chapter_pc_main
#include "../../../runtime/platform-sdl/rt_sdl.c"
#undef main
extern unsigned char chapter_completed(void);
int main(int argc,char **argv)
{
    int result=chapter_pc_main(argc,argv);
    // 23 a completed step; 24 fftdep's [MODE] (FP_DEPLOY_FORMATION): play.py runs the
    // Formation, then the deployment again, as native_deploy.c does on the calculator.
    return result?result:chapter_completed()?22+chapter_completed():0;
}
