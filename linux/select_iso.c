#include <SDL3/SDL.h>
#include <stdio.h>
static SDL_AtomicInt done;
static void selected(void *user, const char *const *files, int filter) {
    if (!files) fprintf(stderr,"ISO selection failed: %s\n",SDL_GetError());
    else if (files[0]) fputs(files[0],stdout);
    SDL_SetAtomicInt(&done,files ? 1 : -1);
}
int main(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr,"Cannot open the ISO chooser: %s\n",SDL_GetError());
        return 1;
    }
    const SDL_DialogFileFilter types[]={{"Xbox ISO","iso;ISO"},{"All files","*"}};
    SDL_ShowOpenFileDialog(selected,NULL,NULL,types,2,NULL,false);
    while (!SDL_GetAtomicInt(&done)) {
        SDL_Event event;
        SDL_WaitEventTimeout(&event,50);
    }
    SDL_Quit();
    return SDL_GetAtomicInt(&done)<0;
}
