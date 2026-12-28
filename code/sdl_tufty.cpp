#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_audio.h>

#include "tufty_platform.h"

static PLATFORM_ASSERT_FAILED(SDLAssertFailed);

static b32 gRunning;
static b32 gPause;
static SDL_Window *pgWindow;
// The input the game is using this frame, so the file dialog can
//      let go of held buttons after it closes
static game_input *pgCurrentInput;
static b32 gDialogWasOpen;

static const int FramebufWidth = 1920;
static const int FramebufHeight = 1080;
static const int FramebufBytesPerPixel = 4;

// @PlatformServicesBegin
DEBUG_OUTPUT(DebugOutput)
{
    char Printbuf[512];
    int PrintbufSize = sizeof(Printbuf);

    va_list Args;
    va_start(Args, pFormat);
    int Len = SDL_vsnprintf(Printbuf, PrintbufSize, pFormat, Args);
    va_end(Args);

    if (Len >= PrintbufSize) {
        SDL_Log("Error: DebugOutput message didn't fit; truncated:");
    }
    SDL_Log("%s", Printbuf);
}

DEBUG_PLATFORM_GET_FILE_SIZE(DEBUGPlatformGetFileSize)
{
    u32 Result = 0;

    SDL_PathInfo Info;
    b32 Found = SDL_GetPathInfo(pFilePath, &Info);
    if (Found && Info.size <= 0xFFFFFFFF) {
        Result = SafeTruncateU64ToU32(Info.size);
    }


    return Result;
}

DEBUG_PLATFORM_FREE_FILE_MEMORY(DEBUGPlatformFreeFileMemory)
{
    SDL_free(pMemory);
}

DEBUG_PLATFORM_READ_ENTIRE_FILE(DEBUGPlatformReadEntireFile)
{
    debug_read_file_result Result = {};

    size_t Size = 0;
    void *pContents = SDL_LoadFile(pFileName, &Size);
    if (pContents) {
        if (Size > 0xFFFFFFFF) {
            SDL_free(pContents);
        }
        else {
            Result.Contents = pContents;
            Result.ContentsSize = SafeTruncateU64ToU32(Size);
        }
    }

    return Result;
}

DEBUG_PLATFORM_WRITE_ENTIRE_FILE(DEBUGPlatformWriteEntireFile)
{
    size_t BytesWritten = 0;

    b32 Saved = SDL_SaveFile(pFilePath, pWriteHere, BufferSize);
    if (Saved) {
        BytesWritten = BufferSize;
    }

    return BytesWritten;
}

DEBUG_PLATFORM_READ_FILE_INTO(DEBUGPlatformReadFileInto)
{
    u32 Result = 0;

    SDL_IOStream *pFile = SDL_IOFromFile(pFilePath, "rb");
    if (!pFile) {
        return Result;
    }

    Sint64 FileSize = SDL_GetIOSize(pFile);
    b32 SizeKnown = (FileSize >= 0);
    b32 Fits = SizeKnown && ((u64)FileSize <= DestSize);
    if (Fits) {
        size_t BytesRead = SDL_ReadIO(pFile, pDest, (size_t)FileSize);
        if (BytesRead == (size_t)FileSize) {
            Result = (u32)BytesRead;
        }
    }

    SDL_CloseIO(pFile);
    return Result;
}

// SDL reports time in nanoseconds since 1970. The game only checks whether
//      a time changed, so the unit doesn't matter
static u64
SDLGetPathWriteTime(char *pPath)
{
    u64 Result = 0;
    SDL_PathInfo Info;
    b32 Found = SDL_GetPathInfo(pPath, &Info);
    if (Found) {
        Result = (u64)Info.modify_time;
    }

    return Result;
}

DEBUG_PLATFORM_GET_FILE_WRITE_TIME(DEBUGPlatformGetFileWriteTime)
{
    u64 Result = SDLGetPathWriteTime(pFileName);
    return Result;
}

DEBUG_PLATFORM_GET_DIR_WRITE_TIME(DEBUGPlatformGetDirWriteTime)
{
    u64 Result = SDLGetPathWriteTime(pDirName);
    return Result;
}

struct sdl_dir_listing
{
    u8 *pCursor;
    u8 *pEnd;
    int Count;
    b32 Overflowed;
};

static SDL_EnumerationResult SDLCALL
SDLAddDirEntry(void *pUserData, const char *pDirName, const char *pFileName)
{
    sdl_dir_listing *pListing = (sdl_dir_listing *)pUserData;

    // Skip hidden files, e.g., ".DS_Store" or "._tile.bmp" on mac
    b32 IsHidden = (pFileName[0] == '.');
    if (IsHidden) {
        return SDL_ENUM_CONTINUE;
    }

    size_t NameLen = SDL_strlen(pFileName);
    size_t ExtensionLen = 4;
    if (NameLen <= ExtensionLen) {
        return SDL_ENUM_CONTINUE;
    }

    const char *pExtension = pFileName + NameLen - ExtensionLen;
    b32 IsBmp = (SDL_strcasecmp(pExtension, ".bmp") == 0);
    if (!IsBmp) {
        return SDL_ENUM_CONTINUE;
    }

    // +1 for the null terminator that separates packed names
    size_t BytesNeeded = NameLen + 1;
    size_t BytesLeft = (size_t)(pListing->pEnd - pListing->pCursor);
    if (BytesNeeded > BytesLeft) {
        pListing->Overflowed = true;
        return SDL_ENUM_SUCCESS;
    }

    SDL_memcpy(pListing->pCursor, pFileName, BytesNeeded);
    pListing->pCursor += BytesNeeded;
    ++pListing->Count;

    return SDL_ENUM_CONTINUE;
}

DEBUG_PLATFORM_GET_LIST_OF_DIR_CONTENTS(DEBUGPlatformGetListOfDirContents)
{
    sdl_dir_listing Listing = {};
    Listing.pCursor = pGamePackedFileNames->Data;
    Listing.pEnd = pGamePackedFileNames->Data + pGamePackedFileNames->Size;

    b32 Listed = SDL_EnumerateDirectory(pDirName, SDLAddDirEntry, &Listing);

    // Same behavior as the old layers for now: report 0 on failure or 
    //      overflow. Giving "too many" its own result is a planned fix.
    if (!Listed || Listing.Overflowed) {
        *pNumFilesFound = 0;
        return;
    }

    *pNumFilesFound = Listing.Count;
}

static const SDL_DialogFileFilter gSaveFilters[] = { 
    {"Tufty project (.tufty)", "tufty"} 
};
static const SDL_DialogFileFilter gLoadFilters[] = {
    { "Tufty project (.tufty)", "tufty" },
    { "All files", "*" },
};

struct sdl_get_file_path_info
{
    char *pDest;
    int DestSize;
    b32 GotPath;
    // Set last, by the callback, which may run on another thread
    SDL_AtomicInt Done;
};

static void SDLCALL
SDLDialogCallback(void *pUserData, const char * const *ppFileList, int Filter)
{
    sdl_get_file_path_info *pResult = (sdl_get_file_path_info *)pUserData;

    // ppFileList is 0 on error, and its first entry is 0 if the user
    //      cancelled. Otherwise the first entry is the chosen path, 
    //      which SDL frees after we return, so copy it out now.
    b32 UserChose = ppFileList && ppFileList[0];
    if (UserChose) {
        int Len = SDL_snprintf(pResult->pDest, pResult->DestSize, "%s", ppFileList[0]);
        pResult->GotPath = (Len < pResult->DestSize);
    }

    SDL_SetAtomicInt(&pResult->Done, 1);
}

// Adds ".tufty" to a save path that doesn't end with it; returns
//      false if there's no room for it
static b32
SDLEnsureProjectExtension(char *pPath, int PathSize)
{
    const char *pExtension = ".tufty";
    size_t PathLen = SDL_strlen(pPath);
    size_t ExtensionLen = SDL_strlen(pExtension);

    if (PathLen >= ExtensionLen) {
        const char *pPathEnd = pPath + PathLen - ExtensionLen;
        b32 HasExtension = (SDL_strcasecmp(pPathEnd, pExtension) == 0);
        if (HasExtension) {
            return true;
        }
    }

    size_t BytesNeeded = PathLen + ExtensionLen + 1;
    if (BytesNeeded > (size_t)PathSize) {
        return false;
    }

    SDL_strlcat(pPath, pExtension, PathSize);
    return true;
}

// Clear every button the game processes after a dialog was opened.
// Handle situation where e.g. user opened save dialog
//      with Ctrl+S, and the OS never got a key release message in
//      the original window, because that release message went to
//      the dialog that was opened with Ctrl+S instead. All mouse
//      buttons are cleared, but mouse position is untouched by this.
static void
SDLClearHeldInput(game_input *pInput)
{
    game_controller_input *pKeyboard = GetController(pInput, 0);
    *pKeyboard = {};
    pKeyboard->IsConnected = true;

    game_mouse_input *pMouse = &pInput->Mouse;
    int MouseButtonCount = (int)ArrayCount(pMouse->Buttons);
    for (int i = 0; i < MouseButtonCount; ++i) {
        pMouse->Buttons[i] = {};
    }

    pInput->DevKeys = {};
}

DEBUG_PLATFORM_GET_FILE_PATH_FROM_DIALOG(DEBUGPlatformGetFilePathFromDialog)
{
    sdl_get_file_path_info GetFilePathInfo = {};
    GetFilePathInfo.pDest = pDest;
    GetFilePathInfo.DestSize = (int)DestSize;

    if (IsSave) {
        int FilterCount = (int)ArrayCount(gSaveFilters);
        SDL_ShowSaveFileDialog(SDLDialogCallback, &GetFilePathInfo, pgWindow,
                               gSaveFilters, FilterCount, 0);
    }
    else {
        int FilterCount = (int)ArrayCount(gLoadFilters);
        SDL_ShowOpenFileDialog(SDLDialogCallback, &GetFilePathInfo, pgWindow,
                               gLoadFilters, FilterCount, 0, false);
    }

    // SDL's dialogs return right away and report the choice later
    //      through the callback. The game expects an answer now,
    //      so wait here, pumping events, which the dialog needs in
    //      order to run on some OSes.
    while (SDL_GetAtomicInt(&GetFilePathInfo.Done) == 0) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }

    // Drop keyboard and mouse events that piled up while the dialog
    //      was open (e.g., the Enter that confirmed it -- we don't
    //      want that Enter keypress message passed to the game window) ...
    SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_MOUSE_WHEEL);
    //      ... and let go of any held buttons (e.g. the game will still consider
    //      Ctrl to be held if the user hit Ctrl+S to open the save dialog,
    //      since it never received a corresponding key release message)
    if (pgCurrentInput) {
        SDLClearHeldInput(pgCurrentInput);
    }
    gDialogWasOpen = true;

    b32 Succeeded = GetFilePathInfo.GotPath;
    if (Succeeded && IsSave) {
        Succeeded = SDLEnsureProjectExtension(pDest, (int)DestSize);
    }

    return Succeeded;
}

PLATFORM_SHOW_MESSAGE_BOX(SDLShowMessageBox)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, pTitle, pMessage, pgWindow);
}

#if SDL_PLATFORM_WINDOWS
    extern "C" __declspec(dllimport) int __stdcall IsDebuggerPresent(void);
#elif SDL_PLATFORM_MACOS
    #include <sys/sysctl.h>
    #include <unistd.h>
#endif

static b32
SDLDebuggerIsAttached(void)
{
#if SDL_PLATFORM_WINDOWS
    b32 Result = IsDebuggerPresent();
#elif SDL_PLATFORM_MACOS
    // Ask the kernel about our own process: it sets the P_TRACED flag
    //      while a debugger is attached
    int Query[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    struct kinfo_proc Info = {};
    size_t InfoSize = sizeof(Info);
    sysctl(Query, 4, &Info, &InfoSize, 0, 0);
    b32 Result = (Info.kp_proc.p_flag & P_TRACED) != 0;
#else
    b32 Result = false;
#endif
    return Result;
}

PLATFORM_ASSERT_FAILED(SDLAssertFailed)
{
    char Message[1024];
    SDL_snprintf(Message, sizeof(Message),
                 "Assertion failed:\n\n%s\n\n%s, line %d",
                 pExpression, pFile, Line);

    DebugOutput("%s", Message);
    SDLShowMessageBox("Tufty: assertion failed", Message);

    b32 DebuggerAttached = SDLDebuggerIsAttached();
    if (DebuggerAttached) {
        __builtin_debugtrap();
        return;
    }

    exit(1);
}
// @PlatformServicesEnd

// @PlatformProfBegin
static u64
ReadCpuTimer(void)
{
#if defined(__x86_64__) || defined(_M_X64)
    u64 Result = __builtin_ia32_rdtsc();
#elif defined(__aarch64__)
    u64 Result = __builtin_arm_rsr64("cntvct_el0");
#else
#error "ReadCpuTimer: unsupported Cpu"
#endif
    return Result;
}

static debug_read_cpu_timer *fpReadCpuTimer = ReadCpuTimer;

static u64
EstimateCpuTimerFreq(void)
{
    u64 Result = 0;
    u64 MsToWait = 100;
    u64 OsFreq = SDL_GetPerformanceFrequency();
    u64 OsWaitTime = OsFreq * MsToWait / 1000;
    
    u64 CpuStart = ReadCpuTimer();
    u64 OsStart = SDL_GetPerformanceCounter();
    u64 OsElapsed = 0;
    while (OsElapsed < OsWaitTime) {
        u64 OsNow = SDL_GetPerformanceCounter();
        OsElapsed = OsNow - OsStart;
    }
    u64 CpuEnd = ReadCpuTimer();
    u64 CpuElapsed = CpuEnd - CpuStart;

    if (OsElapsed) {
        Result = CpuElapsed * OsFreq / OsElapsed;
    }

    return Result;
}

// Platform layer's profile anchors are 0-2047
#define PROFILE_ANCHORS_BASE 0
#define PROFILE_ANCHORS_LIMIT 2047
#define PROFILER 1
#include "prof.h"
#include "prof_report.h"
static global_shared_prof_data gSharedProfData = {};
// @PlatformProfEnd

// @PlatformMemoryBegin
#if SDL_PLATFORM_WINDOWS
    extern "C" __declspec(dllimport) void * __stdcall
    VirtualAlloc(void *pAddress, size_t Size, unsigned long AllocationType, unsigned long Protect);
    static const unsigned long Win32MemCommit = 0x1000;
    static const unsigned long Win32MemReserve = 0x2000;
    static const unsigned long Win32PageReadWrite = 0x04;
#else
    #include <sys/mman.h>
#endif

// For internal builds we put game memory at a fixed address,
//      so pointers into it are the same on every run.
// Note both OS calls below ask for memory already zeroed.
static void *
SDLAllocateGameMemory(size_t Size)
{
#if TUFTY_INTERNAL
    void *pBaseAddress = (void *)Terabytes(2);
#else
    void *pBaseAddress = (void *)0;
#endif

#if SDL_PLATFORM_WINDOWS
    unsigned long AllocationType = Win32MemReserve | Win32MemCommit;
    void *pResult = VirtualAlloc(pBaseAddress, Size, AllocationType, Win32PageReadWrite);
#else
    void *pResult = mmap(pBaseAddress, Size, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANON, -1, 0);
    if (pResult == MAP_FAILED) {
        pResult = 0;
    }
#endif

    return pResult;
}
// @PlatformMemoryEnd

// @PlatformDllBegin
struct sdl_game_code
{
    SDL_SharedObject *pLibrary;
    u64 LastWriteTime;

    // Either can be 0 if loading failed so must check before calling
    game_update_and_render *fpUpdateAndRender;
    game_get_sound_samples *fpGetSoundSamples;

    // Where this copy was loaded from, so unloading can delete it
    char TempPath[1024];
};

#if SDL_PLATFORM_WINDOWS
    static const char *pGameCodeName = "tufty.dll";
    static const char *pTempGameCodeFormat = "tufty_temp_%u.dll";
#else
    static const char *pGameCodeName = "tufty.dylib";
    static const char *pTempGameCodeFormat = "tufty_temp_%u.dylib";
#endif

static u32 GlobalGameCodeLoadCount;

// Builds a Path to a file sitting next to the executable in build/
static void
SDLBuildExePath(const char *pFileName, char *pDest, int DestSize)
{
    const char *pBasePath = SDL_GetBasePath();
    Assert(pBasePath && "SDL_GetBasePath failed");
    SDL_snprintf(pDest, DestSize, "%s%s", pBasePath, pFileName);
}

static sdl_game_code
SDLLoadGameCode(char *pSourcePath)
{
    sdl_game_code Result = {};

    Result.LastWriteTime = SDLGetPathWriteTime(pSourcePath);

    // Each load gets a new temp name: macos caches loaded libraries
    //      by Path, so reusing a name would hand back the old code
    char TempName[64];
    SDL_snprintf(TempName, sizeof(TempName), pTempGameCodeFormat, GlobalGameCodeLoadCount);
    ++GlobalGameCodeLoadCount;
    SDLBuildExePath(TempName, Result.TempPath, sizeof(Result.TempPath));

    // Load a copy so the compiler can overwrite the original while
    //      the game is running
    b32 Copied = SDL_CopyFile(pSourcePath, Result.TempPath);
    if (!Copied) {
        SDL_Log("couldn't copy %s: %s", pSourcePath, SDL_GetError());
        return Result;
    }

    Result.pLibrary = SDL_LoadObject(Result.TempPath);
    if (!Result.pLibrary) {
        SDL_Log("couldn't load %s: %s", Result.TempPath, SDL_GetError());
        return Result;
    }

    SDL_FunctionPointer fpUpdateAndRender = 
        SDL_LoadFunction(Result.pLibrary, "GameUpdateAndRender");
    SDL_FunctionPointer fpGetSoundSamples = 
        SDL_LoadFunction(Result.pLibrary, "GameGetSoundSamples");

    // Only accept the code if both functions are there
    if (fpUpdateAndRender && fpGetSoundSamples) {
        Result.fpUpdateAndRender = (game_update_and_render *)fpUpdateAndRender;
        Result.fpGetSoundSamples = (game_get_sound_samples *)fpGetSoundSamples;
    }

    return Result;
}

static void
SDLUnloadGameCode(sdl_game_code *pGame)
{
    if (pGame->pLibrary) {
        SDL_UnloadObject(pGame->pLibrary);
        // Delete temp copy so they don't pile up in build/
        SDL_RemovePath(pGame->TempPath);
    }

    *pGame = {};
}

static b32
SDLShouldReloadGameCode(sdl_game_code *pGame, char *pSourcePath, char *pLockPath)
{
    u64 WriteTime = SDLGetPathWriteTime(pSourcePath);
    b32 TimeChanged = (WriteTime != pGame->LastWriteTime);

    SDL_PathInfo Info;
    b32 BuildInProgress = SDL_GetPathInfo(pLockPath, &Info);

    b32 Result = (TimeChanged && !BuildInProgress);
    return Result;
}
// @PlatformDllEnd

// @PlatformInputBegin
static void
SDLProcessButton(game_button_state *pNewState, b32 IsDown)
{
    if (pNewState->EndedDown != IsDown) {
        pNewState->EndedDown = IsDown;
        ++pNewState->HalfTransitionCount;
    }
}

static void
SDLPrepareInput(game_input *pNewInput, game_input *pOldInput)
{
    game_controller_input *pOldKeyboard = GetController(pOldInput, 0);
    game_controller_input *pNewKeyboard = GetController(pNewInput, 0);
    *pNewKeyboard = {};
    pNewKeyboard->IsConnected = true;
    int ButtonCount = (int)ArrayCount(pNewKeyboard->Buttons);
    for (int i = 0; i < ButtonCount; ++i) {
        b32 WasDown = pOldKeyboard->Buttons[i].EndedDown;
        pNewKeyboard->Buttons[i].EndedDown = WasDown;
    }

    game_mouse_input *pOldMouse = &pOldInput->Mouse;
    game_mouse_input *pNewMouse = &pNewInput->Mouse;
    *pNewMouse = {};
    int MouseButtonCount = (int)ArrayCount(pNewMouse->Buttons);
    for (int i = 0; i < MouseButtonCount; ++i) {
        b32 WasDown = pOldMouse->Buttons[i].EndedDown;
        pNewMouse->Buttons[i].EndedDown = WasDown;
    }

    dev_keys *pOldDevKeys = &pOldInput->DevKeys;
    dev_keys *pNewDevKeys = &pNewInput->DevKeys;
    *pNewDevKeys = {};
    int DevKeyCount = (int)ArrayCount(pNewDevKeys->Keys);
    for (int i = 0; i < DevKeyCount; ++i) {
        b32 WasDown = pOldDevKeys->Keys[i].EndedDown;
        pNewDevKeys->Keys[i].EndedDown = WasDown;
    }
}

static void
SDLProcessKey(SDL_Scancode Key, b32 IsDown, 
              game_controller_input *pKeyboard, dev_keys *pDevKeys)
{
    game_button_state *pButton = 0;
    switch (Key) {
        case SDL_SCANCODE_W:        pButton = &pKeyboard->MoveUp; break;
        case SDL_SCANCODE_A:        pButton = &pKeyboard->MoveLeft; break;
        case SDL_SCANCODE_S:        pButton = &pKeyboard->MoveDown; break;
        case SDL_SCANCODE_D:        pButton = &pKeyboard->MoveRight; break;
        case SDL_SCANCODE_Q:        pButton = &pKeyboard->LeftShoulder; break;
        case SDL_SCANCODE_E:        pButton = &pKeyboard->RightShoulder; break;
        case SDL_SCANCODE_I:        pButton = &pKeyboard->ActionUp; break;
        case SDL_SCANCODE_J:        pButton = &pKeyboard->ActionLeft; break;
        case SDL_SCANCODE_K:        pButton = &pKeyboard->ActionDown; break;
        case SDL_SCANCODE_L:        pButton = &pKeyboard->ActionRight; break;
        case SDL_SCANCODE_ESCAPE:   pButton = &pKeyboard->Start; break;
        case SDL_SCANCODE_SPACE:    pButton = &pKeyboard->Back; break;
        case SDL_SCANCODE_UP:       pButton = &pKeyboard->ZoomIn; break;
        case SDL_SCANCODE_DOWN:     pButton = &pKeyboard->ZoomOut; break;
#if TUFTY_INTERNAL
        case SDL_SCANCODE_F1:       pButton = &pDevKeys->F1; break;
        case SDL_SCANCODE_F2:       pButton = &pDevKeys->F2; break;
        case SDL_SCANCODE_F3:       pButton = &pDevKeys->F3; break;
        case SDL_SCANCODE_F4:       pButton = &pDevKeys->F4; break;
        case SDL_SCANCODE_F5:       pButton = &pDevKeys->F5; break;
        case SDL_SCANCODE_F6:       pButton = &pDevKeys->F6; break;
        case SDL_SCANCODE_F7:       pButton = &pDevKeys->F7; break;
        case SDL_SCANCODE_F8:       pButton = &pDevKeys->F8; break;
        case SDL_SCANCODE_F9:       pButton = &pDevKeys->F9; break;
        case SDL_SCANCODE_F10:      pButton = &pDevKeys->F10; break;
        case SDL_SCANCODE_Z:        pButton = &pDevKeys->Z; break;
        case SDL_SCANCODE_Y:        pButton = &pDevKeys->Y; break;
        case SDL_SCANCODE_C:        pButton = &pDevKeys->C; break;
#if SDL_PLATFORM_MACOS
        // We capture Command key and store it as dev_keys.Ctrl on MacOS
        case SDL_SCANCODE_LGUI:     pButton = &pDevKeys->Ctrl; break;
        case SDL_SCANCODE_RGUI:     pButton = &pDevKeys->Ctrl; break;
#else
        case SDL_SCANCODE_LCTRL:    pButton = &pDevKeys->Ctrl; break;
        case SDL_SCANCODE_RCTRL:    pButton = &pDevKeys->Ctrl; break;
#endif
#endif
        default: break;
    }

    if (pButton) {
        SDLProcessButton(pButton, IsDown);
    }

#if TUFTY_INTERNAL
    b32 PausePressed = (Key == SDL_SCANCODE_P) && IsDown;
    if (PausePressed) {
        gPause = !gPause;
    }
#endif
}

static void
SDLProcessMouseButton(u8 Button, b32 IsDown, game_mouse_input *pMouse)
{
    game_button_state *pButton = 0;
    if (Button == SDL_BUTTON_LEFT) {
        pButton = &pMouse->Primary;
    }
    else if (Button == SDL_BUTTON_MIDDLE) {
        pButton = &pMouse->WheelClick;
    }
    else if (Button == SDL_BUTTON_RIGHT) {
        pButton = &pMouse->Secondary;
    }

    if (pButton) {
        SDLProcessButton(pButton, IsDown);
    }
}

// Convert mouse position from window units to framebuf pixels,
//      accounting for pixel density and integer scaling 
static void
SDLGetMouseFramebufPosition(SDL_Renderer *pRenderer, game_mouse_input *pMouse)
{
    // Get the mouse position relative to the window's top-left corner,
    //      in "window units". On Windows, 1 window unit = 1 pixel,
    //      but on macos retina displays, 1 window unit = 2 pixels. 
    f32 MouseWindowX = 0;
    f32 MouseWindowY = 0;
    SDL_GetMouseState(&MouseWindowX, &MouseWindowY);

    // Convert to pixel positions in the game's framebuffer
    f32 MouseFramebufX = 0;
    f32 MouseFramebufY = 0;
    SDL_RenderCoordinatesFromWindow(pRenderer, MouseWindowX, MouseWindowY,
                                    &MouseFramebufX, &MouseFramebufY);

    // Convert from float to int coordinates
    f32 FlooredMouseX = SDL_floorf(MouseFramebufX);
    f32 FlooredMouseY = SDL_floorf(MouseFramebufY);
    pMouse->X = (s32)FlooredMouseX;
    pMouse->Y = (s32)FlooredMouseY;
}
// @PlatformInputEnd

int
main(int ArgCount, char **Args)
{
    // Point fpAssertFailed at SDLAssertFailed so that sdl_tufty.cpp can use the Assert macro
    //      in the same way that tufty.cpp does
    fpAssertFailed = SDLAssertFailed;
    pgSharedProfData = &gSharedProfData;
    BeginProfile();

    u64 CpuTimerFreq = EstimateCpuTimerFreq();

    bool InitOk = SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    Assert(InitOk && "SDL_Init failed");

    SDL_Window *pWindow = SDL_CreateWindow("Tufty", 
                                          FramebufWidth, FramebufHeight, 
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    Assert(pWindow && "SDL_CreateWindow failed");
    pgWindow = pWindow;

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
    Assert(pRenderer && "SDL_CreateRenderer failed");

    // Passing 1 below means present with every vertical refresh
    b32 VSyncOk = SDL_SetRenderVSync(pRenderer, 1);
    Assert(VSyncOk && "SDL_SetRenderVSync failed");

    b32 PresentationOk = SDL_SetRenderLogicalPresentation(pRenderer,
                                                          FramebufWidth,
                                                          FramebufHeight,
                                                          SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    Assert(PresentationOk && "SDL_SetRenderLogicalPresentation failed");

    SDL_Texture *pTexture = SDL_CreateTexture(pRenderer,
                                              SDL_PIXELFORMAT_XRGB8888,
                                              SDL_TEXTUREACCESS_STREAMING,
                                              FramebufWidth,
                                              FramebufHeight);
    Assert(pTexture && "SDL_CreateTexture failed");

    b32 ScaleModeOk = SDL_SetTextureScaleMode(pTexture, SDL_SCALEMODE_NEAREST);
    Assert(ScaleModeOk && "SDL_SetTextureScaleMode failed");

    game_offscreen_buffer Framebuf = {};
    Framebuf.Width = FramebufWidth;
    Framebuf.Height = FramebufHeight;
    Framebuf.BytesPerPixel = FramebufBytesPerPixel;
    Framebuf.Pitch = FramebufWidth * FramebufBytesPerPixel;
    size_t FramebufSize = (size_t)Framebuf.Pitch * Framebuf.Height;
    Framebuf.pMemory = SDL_calloc(1, FramebufSize);
    Assert(Framebuf.pMemory && "framebuffer allocation failed");

    SDL_DisplayID Display = SDL_GetDisplayForWindow(pWindow);
    const SDL_DisplayMode *pMode = SDL_GetCurrentDisplayMode(Display);
    f32 RefreshHz = 60.0f;
    if (pMode && (pMode->refresh_rate > 0.0f)) {
        RefreshHz = pMode->refresh_rate;
    }
    f32 TargetSecondsPerFrame = 1.0f / RefreshHz;

    SDL_AudioSpec AudioSpec = {};
    AudioSpec.format = SDL_AUDIO_S16;
    AudioSpec.channels = 2;
    AudioSpec.freq = 48000;
    SDL_AudioStream *pAudioStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, 
                                                              &AudioSpec, 0, 0);

    // Run the game even if no sound hardware detected, but at least log it
    if (pAudioStream) {
        SDL_ResumeAudioStreamDevice(pAudioStream);
    }
    else {
        SDL_Log("no audio: %s", SDL_GetError());
    }

    // Here a "sample" is one left + right pair, which is what the
    //      game's SampleCount counts
    int BytesPerSample = sizeof(s16) * AudioSpec.channels;

    // Allocate one second of room, which is way more than one frame will
    //      ever need
    int MaxSamples = AudioSpec.freq;
    s16 *pSamples = (s16 *)SDL_calloc(MaxSamples, BytesPerSample);
    Assert(pSamples && "audio sample buffer allocation failed");

    // Keep about two frames' worth of sound queued: enough that one
    //      slow frame doesn't run the queue dry and produce an artifact,
    //      but little enough that sound isn't noticeably late
    f32 TargetQueuedSeconds = 2.0f * TargetSecondsPerFrame;
    int TargetQueuedSamples = (int)(TargetQueuedSeconds * AudioSpec.freq);
    Assert(TargetQueuedSamples <= MaxSamples);

    game_memory GameMemory = {};
    GameMemory.PermanentStorageSize = Megabytes(64);
    GameMemory.TransientStorageSize = Gigabytes(1);
    GameMemory.pgSharedProfData = &gSharedProfData;
    GameMemory.fpDEBUGPlatformFreeFileMemory = DEBUGPlatformFreeFileMemory;
    GameMemory.fpDEBUGPlatformReadEntireFile = DEBUGPlatformReadEntireFile;
    GameMemory.fpDEBUGPlatformWriteEntireFile = DEBUGPlatformWriteEntireFile;
    GameMemory.fpDEBUGPlatformGetFileSize = DEBUGPlatformGetFileSize;
    GameMemory.fpDEBUGPlatformReadFileInto = DEBUGPlatformReadFileInto;
    GameMemory.fpDEBUGPlatformGetFileWriteTime = DEBUGPlatformGetFileWriteTime;
    GameMemory.fpDEBUGPlatformGetDirWriteTime = DEBUGPlatformGetDirWriteTime;
    GameMemory.fpDEBUGPlatformGetListOfDirContents = DEBUGPlatformGetListOfDirContents;
    GameMemory.fpDEBUGPlatformGetFilePathFromDialog = DEBUGPlatformGetFilePathFromDialog;
    GameMemory.fpDebugOutput = DebugOutput;
    GameMemory.fpDEBUGReadCpuTimer = ReadCpuTimer;
    GameMemory.fpPlatformShowMessageBox = SDLShowMessageBox;
    GameMemory.fpPlatformAssertFailed = SDLAssertFailed;

    size_t TotalSize = GameMemory.PermanentStorageSize + GameMemory.TransientStorageSize;
    void *pGameMemoryBlock = SDLAllocateGameMemory(TotalSize);
    Assert(pGameMemoryBlock && "game memory allocation failed");
    GameMemory.pPermanentStorage = pGameMemoryBlock;
    GameMemory.pTransientStorage = (u8 *)pGameMemoryBlock + GameMemory.PermanentStorageSize;

    char SourceGameCodePath[1024];
    char LockPath[1024];
    SDLBuildExePath(pGameCodeName, SourceGameCodePath, sizeof(SourceGameCodePath));
    SDLBuildExePath("lock.tmp", LockPath, sizeof(LockPath));
    sdl_game_code Game = SDLLoadGameCode(SourceGameCodePath);
    Assert(Game.fpUpdateAndRender && "couldn't load the game code");

    SDL_Log("refresh: %.2f Hz | cpu timer: %llu Hz | memory at %p",
            RefreshHz, CpuTimerFreq, pGameMemoryBlock);

    game_input Inputs[2] = {};
    game_input *pNewInput = &Inputs[0];
    game_input *pOldInput = &Inputs[1];

    u64 LastCounter = ReadCpuTimer();

    //@PlatformGameLoopBegin
    gRunning = true;
    while (gRunning) {
        b32 ShouldReload = SDLShouldReloadGameCode(&Game, SourceGameCodePath, LockPath);
        if (ShouldReload) {
            SDLUnloadGameCode(&Game);
            Game = SDLLoadGameCode(SourceGameCodePath);
            SDL_Log("reloaded game code: %s", Game.TempPath);
        }

        SDLPrepareInput(pNewInput, pOldInput);
        game_controller_input *pKeyboard = GetController(pNewInput, 0);

        SDL_Event Event;
        while (SDL_PollEvent(&Event)) {
            if (Event.type == SDL_EVENT_QUIT) {
                gRunning = false;
            }
            else if (Event.type == SDL_EVENT_KEY_DOWN
                     || Event.type == SDL_EVENT_KEY_UP) {

                        // Ignore the OS repeating a held key
                        if (Event.key.repeat == false) {
                            b32 IsDown = Event.key.down;
                            SDLProcessKey(Event.key.scancode, IsDown, pKeyboard, &pNewInput->DevKeys);
                    }
            }
            else if (Event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
                     || Event.type == SDL_EVENT_MOUSE_BUTTON_UP) {

                        b32 IsDown = Event.button.down;
                        SDLProcessMouseButton(Event.button.button, IsDown, &pNewInput->Mouse);
            }
        }

        SDLGetMouseFramebufPosition(pRenderer, &pNewInput->Mouse);
        
        if (gPause == false) {
            pNewInput->dtForFrame = TargetSecondsPerFrame;
            pNewInput->CpuTimerReading = ReadCpuTimer();
            pgCurrentInput = pNewInput;

            if (Game.fpUpdateAndRender) {
                Game.fpUpdateAndRender(&GameMemory, pNewInput, &Framebuf);
            }

            if (pAudioStream && Game.fpGetSoundSamples) {
                int QueuedBytes = SDL_GetAudioStreamQueued(pAudioStream);
                int QueuedSamples = QueuedBytes / BytesPerSample;
                int SamplesToWrite = TargetQueuedSamples - QueuedSamples;
                if (SamplesToWrite > 0) {
                    game_sound_output_buffer SoundBuf = {};
                    SoundBuf.SamplesPerSecond = AudioSpec.freq;
                    SoundBuf.SampleCount = SamplesToWrite;
                    SoundBuf.Samples = pSamples;
                    Game.fpGetSoundSamples(&GameMemory, &SoundBuf);

                    int BytesToWrite = SamplesToWrite * BytesPerSample;
                    SDL_PutAudioStreamData(pAudioStream, pSamples, BytesToWrite);
                }
            }

            if (gDialogWasOpen) {
                // This frame lasted as long as the dialog was open, so
                //      restart the frame timer rather than report a 
                //      multisecond frame
                LastCounter = ReadCpuTimer();
                gDialogWasOpen = false;
            }
        }

        SDL_UpdateTexture(pTexture, NULL, Framebuf.pMemory, Framebuf.Pitch);
        SDL_RenderClear(pRenderer);
        SDL_RenderTexture(pRenderer, pTexture, NULL, NULL);
        SDL_RenderPresent(pRenderer);

        u64 EndCounter = ReadCpuTimer();
        u64 FrameTicks = EndCounter - LastCounter;
        pOldInput->Fps = (f32)CpuTimerFreq / (f32)FrameTicks;
        LastCounter = EndCounter;

        game_input *pTemp = pNewInput;
        pNewInput = pOldInput;
        pOldInput = pTemp;
    }
    //@PlatformGameLoopEnd

    EndAndPrintProfile();
    SDLUnloadGameCode(&Game);

    SDL_free(Framebuf.pMemory);
    SDL_DestroyTexture(pTexture);
    SDL_DestroyRenderer(pRenderer);
    SDL_DestroyWindow(pWindow);
    SDL_DestroyAudioStream(pAudioStream);
    SDL_free(pSamples);
    SDL_Quit();

    return 0;
}
