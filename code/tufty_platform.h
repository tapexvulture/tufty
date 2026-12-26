#pragma once

// *** TYPES, UTILITY FUNCTIONS, AND MACROS HERE SO BOTH GAME AND PLATFORM CAN USE ***
extern "C" {

#include <stdint.h>
#include <cassert>
#include <stddef.h>

#define PLATFORM_ASSERT_FAILED(name) void name(const char *pExpression, const char *pFile, int Line)
    typedef PLATFORM_ASSERT_FAILED(platform_assert_failed);

    // For actual bugs, when the code is wrong: Stops the program with a message box,
    //      including in the artist's builds. It has to be a macro so it can capture
    //      the expression's text, the file, and the line. Each side (game, platform)
    //      provides its own fpAssertFailed.
#define Assert(Expression) \
    do { \
        if (!(Expression)) { \
            fpAssertFailed(#Expression, __FILE__, __LINE__); \
        } \
    } while (0)
static platform_assert_failed *fpAssertFailed;

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef s32 b32;
typedef float f32;
typedef double f64;
typedef size_t size_t;

#define ArrayCount(Array) (sizeof(Array) / sizeof(Array[0]))

#define Kilobytes(N) (((size_t)N) * 1024)
#define Megabytes(N) (Kilobytes(N) * 1024)
#define Gigabytes(N) (Megabytes(N) * 1024)
#define Terabytes(N) (Gigabytes(N) * 1024)

#define MAX_ANCHORS 4096
#define RES_X 1920.0f
#define RES_Y 1080.0f
#define BPP 4

u32
SafeTruncateU64ToU32(u64 SixtyFour)
{
    Assert(SixtyFour <= 0xFFFFFFFF);
    u32 Result = (u32)SixtyFour;

    return(Result);
}

void
CatStrings(size_t SourceACount, char *SourceA,
           size_t SourceBCount, char *SourceB,
           size_t DestCount, char *Dest)
{
    // TODO(casey): Dest bounds checking!

    for(int Index = 0;
        Index < SourceACount;
        ++Index)
    {
        *Dest++ = *SourceA++;
    }

    for(int Index = 0;
        Index < SourceBCount;
        ++Index)
    {
        *Dest++ = *SourceB++;
    }

    *Dest++ = 0;
}

struct buffer
{
    size_t Size;
    u8 *Data;
};

// *** SERVICES THE PLATFORM PROVIDES TO THE GAME ***

#if TUFTY_INTERNAL
// Casey says we need to write better versions for any shipping version of the game, since these will
//      block the thread and the write doesn't protect against lost data


typedef struct debug_read_file_result
{
    u32 ContentsSize;
    void *Contents;
} debug_read_file_result;


#define DEBUG_PLATFORM_GET_FILE_SIZE(name) u32 name(char *pFilePath)
typedef DEBUG_PLATFORM_GET_FILE_SIZE(debug_platform_get_file_size);

#define DEBUG_PLATFORM_FREE_FILE_MEMORY(name) void name(void *pMemory)
typedef DEBUG_PLATFORM_FREE_FILE_MEMORY(debug_platform_free_file_memory);

#define DEBUG_PLATFORM_READ_ENTIRE_FILE(name) debug_read_file_result name(char *pFileName)
typedef DEBUG_PLATFORM_READ_ENTIRE_FILE(debug_platform_read_entire_file);

#define DEBUG_PLATFORM_WRITE_ENTIRE_FILE(name) size_t name(char *pFilePath, size_t BufferSize, void *pWriteHere)
typedef DEBUG_PLATFORM_WRITE_ENTIRE_FILE(debug_platform_write_entire_file);

#define DEBUG_PLATFORM_GET_FILE_WRITE_TIME(name) u64 name(char *pFileName)
typedef DEBUG_PLATFORM_GET_FILE_WRITE_TIME(debug_platform_get_file_write_time);

#define DEBUG_PLATFORM_GET_DIR_WRITE_TIME(name) u64 name(char *pDirName)
typedef DEBUG_PLATFORM_GET_DIR_WRITE_TIME(debug_platform_get_dir_write_time);

#define DEBUG_PLATFORM_GET_LIST_OF_DIR_CONTENTS(name) void name(buffer *pGamePackedFileNames, char *pDirName, int *pNumFilesFound)
typedef DEBUG_PLATFORM_GET_LIST_OF_DIR_CONTENTS(debug_platform_get_list_of_dir_contents);

// this returns either the number of bytes read, or 0 if the file was missing, too big, or locked
#define DEBUG_PLATFORM_READ_FILE_INTO(name) u32 name(char *pFilePath, u32 DestSize, void *pDest)
typedef DEBUG_PLATFORM_READ_FILE_INTO(debug_platform_read_file_into);

// // IsSave is true if the user is saving; if they are loading, set it to false. Return value is bool for success/fail
#define DEBUG_PLATFORM_GET_FILE_PATH_FROM_DIALOG(name) b32 name(char *pDest, size_t DestSize, b32 IsSave)
typedef DEBUG_PLATFORM_GET_FILE_PATH_FROM_DIALOG(debug_platform_get_file_path_from_dialog);
//
#define DEBUG_OUTPUT(name) void name(const char *pFormat, ...)
typedef DEBUG_OUTPUT(debug_output);

#define DEBUG_READ_CPU_TIMER(name) u64 name(void)
typedef DEBUG_READ_CPU_TIMER(debug_read_cpu_timer);

#endif

#define PLATFORM_SHOW_MESSAGE_BOX(name) void name(const char *pTitle, const char *pMessage)
typedef PLATFORM_SHOW_MESSAGE_BOX(platform_show_message_box);

// *** SERVICES THE GAME PROVIDES TO THE PLATFORM ***

typedef struct game_offscreen_buffer
{
    void *pMemory;
    int Width;
    int Height;
    int Pitch;
    int BytesPerPixel;
} game_offscreen_buffer;

typedef struct game_sound_output_buffer
{
    int SamplesPerSecond;
    int SampleCount;
    s16 *Samples;
} game_sound_output_buffer;

typedef struct game_button_state
{
    int HalfTransitionCount;
    b32 EndedDown;
} game_button_state;

typedef struct game_controller_input
{
    b32 IsConnected;
    b32 IsAnalog;
    f32 StickAverageX;
    f32 StickAverageY;

    union
    {
        game_button_state Buttons[15];
        struct
        {
            game_button_state MoveUp;
            game_button_state MoveDown;
            game_button_state MoveLeft;
            game_button_state MoveRight;
            
            game_button_state ActionUp;
            game_button_state ActionDown;
            game_button_state ActionLeft;
            game_button_state ActionRight;
            
            game_button_state LeftShoulder;
            game_button_state RightShoulder;

            game_button_state Back;
            game_button_state Start;

            game_button_state ZoomIn;
            game_button_state ZoomOut;

            game_button_state FreeCamera;

            // All new controller buttons go above this line
            game_button_state Terminator;
        };
    };
} game_controller_input;

static const size_t GameControllerInputButtonCount = 
    (offsetof(game_controller_input, Terminator) - offsetof(game_controller_input, Buttons)) / sizeof(game_button_state);

static const size_t GameControllerInputArrayLen = sizeof(game_controller_input::Buttons) / sizeof(game_button_state);

static_assert(GameControllerInputButtonCount == GameControllerInputArrayLen, "Wrong length declaration for game_controller_input array");

typedef struct game_mouse_input
{
    s32 X, Y;

    // Unused for now
    s32 WheelDelta;

    union
    {
        game_button_state Buttons[3];
        struct
        {
            game_button_state Primary;
            game_button_state WheelClick;
            game_button_state Secondary;

            // All new mouse buttons go above this line
            game_button_state Terminator;
        };
    };
} game_mouse_input;

static const size_t GameMouseInputButtonCount = 
(offsetof(game_mouse_input, Terminator) - offsetof(game_mouse_input, Buttons)) / sizeof(game_button_state);

static const size_t GameMouseInputArrayLen = sizeof(game_mouse_input::Buttons) / sizeof(game_button_state);

static_assert(GameMouseInputButtonCount == GameMouseInputArrayLen, "Wrong length declaration for game_mouse_input array");

typedef struct dev_keys
{
    // struct to store state of keys we use for dev tool purposes.
    // Note(Aaron): We do not use F11 or F12 because those are not on my special keyboard :)
    //
    union
    {
        game_button_state Keys[14];
        struct
        {
            game_button_state F1;
            game_button_state F2;
            game_button_state F3;
            game_button_state F4;
            game_button_state F5;
            game_button_state F6;
            game_button_state F7;
            game_button_state F8;
            game_button_state F9;
            game_button_state F10;
            game_button_state Z;
            game_button_state Y;
            game_button_state C;
            // On Mac we sub in the Command key for Control, and ignore presses on
            //      the literal Control key on the Mac keyboard.
            game_button_state Ctrl;

            // All new dev keys go above this line
            game_button_state Terminator;
        };
    };
} dev_keys;

static const size_t DevKeysButtonCount = 
    (offsetof(dev_keys, Terminator) - offsetof(dev_keys, Keys)) / sizeof(game_button_state);

static const size_t DevKeysArrayLen = sizeof(dev_keys::Keys) / sizeof(game_button_state);

static_assert(DevKeysButtonCount == DevKeysArrayLen, "Wrong length declaration for dev_keys array");

typedef struct game_input
{
    game_mouse_input Mouse;

    f32 dtForFrame;
    f32 Fps;
    u64 CpuTimerReading;

    game_controller_input Controllers[5];
    dev_keys DevKeys;
} game_input;

game_controller_input *
GetController(game_input *Input, int ControllerIdx)
{
    Assert(ControllerIdx < ArrayCount(Input->Controllers));

    game_controller_input *Result = &Input->Controllers[ControllerIdx];

    return(Result);
}

struct profile_anchor
{
    u64 TscElapsedExclusive;
    u64 TscElapsedInclusive;
    u64 HitCount;
    const char *Label;
};

struct global_shared_prof_data
{
    u32 gProfilerParent;
    profile_anchor gProfileAnchors[MAX_ANCHORS];
};

typedef struct game_memory
{
    b32 IsInitialized;

    size_t PermanentStorageSize;
    void *pPermanentStorage; // platform must clear to zero at startup

    size_t TransientStorageSize;
    void *pTransientStorage; // platform must clear to zero at startup

    global_shared_prof_data *pgSharedProfData;

    debug_platform_free_file_memory *fpDEBUGPlatformFreeFileMemory;
    debug_platform_read_entire_file *fpDEBUGPlatformReadEntireFile;
    debug_platform_write_entire_file *fpDEBUGPlatformWriteEntireFile;
    debug_platform_get_file_size *fpDEBUGPlatformGetFileSize;
    debug_platform_read_file_into *fpDEBUGPlatformReadFileInto;
    debug_platform_get_file_write_time *fpDEBUGPlatformGetFileWriteTime;
    debug_platform_get_dir_write_time *fpDEBUGPlatformGetDirWriteTime;
    debug_platform_get_list_of_dir_contents *fpDEBUGPlatformGetListOfDirContents;
    debug_platform_get_file_path_from_dialog *fpDEBUGPlatformGetFilePathFromDialog;
    debug_output *fpDebugOutput;
    debug_read_cpu_timer *fpDEBUGReadCpuTimer;

    // not prefaced with "debug" because these ship in non-debug builds
    platform_show_message_box *fpPlatformShowMessageBox;
    platform_assert_failed *fpPlatformAssertFailed;
} game_memory;

#define GAME_UPDATE_AND_RENDER(name) void name(game_memory *pMemory, game_input *pInput, game_offscreen_buffer *pOsFramebuf)
typedef GAME_UPDATE_AND_RENDER(game_update_and_render);

#define GAME_GET_SOUND_SAMPLES(name) void name(game_memory *pMemory, game_sound_output_buffer *pSoundBuffer)
typedef GAME_GET_SOUND_SAMPLES(game_get_sound_samples);

}

