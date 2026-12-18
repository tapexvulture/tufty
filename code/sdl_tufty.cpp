#include <assert.h>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>

#include "tufty_platform.h"

static bool GlobalRunning;

static const int FramebufWidth = 1920;
static const int FramebufHeight = 1080;
static const int FramebufBytesPerPixel = 4;

static void
DrawTestPattern(game_offscreen_buffer *pBuf, int XOffset)
{
    u8 *pRow = (u8 *)pBuf->pMemory;
    for (int Y = 0; Y < pBuf->Height; ++Y) {
        u32 *pPixel = (u32 *)pRow;
        for (int X = 0; X < pBuf->Width; ++X) {
            u32 Color;
            b32 InChecker = (X < 200) && (Y < 200);
            if (InChecker) {
                b32 IsWhite = ((X + Y) % 2) == 0;
                Color = IsWhite ? 0xFFFFFFFF : 0xFF000000;
            }
            else {
                u8 Blue = (u8)(X + XOffset);
                u8 Green = (u8)Y;
                u32 GreenBits = (u32)Green << 8;
                Color = GreenBits | Blue;
            }
            *pPixel = Color;
            ++pPixel;
        }
        pRow += pBuf->Pitch;
    }
}

int
main(int ArgCount, char **Args)
{
    bool InitOk = SDL_Init(SDL_INIT_VIDEO);
    assert(InitOk && "SDL_Init failed");

    SDL_Window *pWindow = SDL_CreateWindow("Tufty", 
                                          FramebufWidth, FramebufHeight, 
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    assert(pWindow && "SDL_CreateWindow failed");

    // Window sizes are in "window units", which aren't always pixels
    //      (Retina: 1 unit = 2 pixels). Size the window so its drawable
    //      area is exactly 1920 x 1080 real pixels
    f32 PixelDensity = SDL_GetWindowPixelDensity(pWindow);
    int WindowWidth = (int)(FramebufWidth / PixelDensity);
    int WindowHeight = (int)(FramebufHeight / PixelDensity);
    SDL_SetWindowSize(pWindow, WindowWidth, WindowHeight);
    SDL_SetWindowPosition(pWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(pWindow);
    SDL_SyncWindow(pWindow);

    SDL_Renderer *pRenderer = SDL_CreateRenderer(pWindow, NULL);
    assert(pRenderer && "SDL_CreateRenderer failed");

    b32 VSyncOk = SDL_SetRenderVSync(pRenderer, 1);
    assert(VSyncOk && "SDL_SetRenderVSync failed");

    b32 PresentationOk = SDL_SetRenderLogicalPresentation(pRenderer,
                                                          FramebufWidth,
                                                          FramebufHeight,
                                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    assert(PresentationOk && "SDL_SetRenderLogicalPresentation failed");

    SDL_Texture *pTexture = SDL_CreateTexture(pRenderer,
                                              SDL_PIXELFORMAT_XRGB8888,
                                              SDL_TEXTUREACCESS_STREAMING,
                                              FramebufWidth,
                                              FramebufHeight);
    assert(pTexture && "SDL_CreateTexture failed");

    b32 ScaleModeOk = SDL_SetTextureScaleMode(pTexture, SDL_SCALEMODE_NEAREST);
    assert(ScaleModeOk && "SDL_SetTextureScaleMode failed");

    game_offscreen_buffer Framebuf = {};
    Framebuf.Width = FramebufWidth;
    Framebuf.Height = FramebufHeight;
    Framebuf.BytesPerPixel = FramebufBytesPerPixel;
    Framebuf.Pitch = FramebufWidth * FramebufBytesPerPixel;
    mem_idx FramebufSize = (mem_idx)Framebuf.Pitch * Framebuf.Height;
    Framebuf.pMemory = SDL_calloc(1, FramebufSize);
    assert(Framebuf.pMemory && "framebuffer allocation failed");

    int PixelWidth = 0;
    int PixelHeight = 0;
    SDL_GetWindowSizeInPixels(pWindow, &PixelWidth, &PixelHeight);
    const char *pRendererName = SDL_GetRendererName(pRenderer);
    SDL_Log("renderer: %s | pixel density: %.2f", pRendererName, PixelDensity);
    SDL_Log("window: %dx%d units = %dx%d pixels", WindowWidth, WindowHeight, PixelWidth, PixelHeight);

    int XOffset = 0;
    GlobalRunning = true;
    while (GlobalRunning) {
        SDL_Event Event;
        while (SDL_PollEvent(&Event)) {
            if (Event.type == SDL_EVENT_QUIT) {
                GlobalRunning = false;
            }
        }
        DrawTestPattern(&Framebuf, XOffset);
        ++XOffset;

        SDL_UpdateTexture(pTexture, NULL, Framebuf.pMemory, Framebuf.Pitch);
        SDL_RenderClear(pRenderer);
        SDL_RenderTexture(pRenderer, pTexture, NULL, NULL);
        SDL_RenderPresent(pRenderer);
    }

    SDL_free(Framebuf.pMemory);
    SDL_DestroyTexture(pTexture);
    SDL_DestroyRenderer(pRenderer);
    SDL_DestroyWindow(pWindow);
    SDL_Quit();

    return 0;
}
