#pragma once

#if TUFTY_INTERNAL
#include <stdio.h>
#include <stdarg.h>
#endif
#include "tufty_platform.h"
#include <math.h>
#include <string.h>

#include "types.h"

// headers everyone needs
#include "tufty_math.h"
#include "myrandom.h"

#define NIL 0
#define PI 3.14159265358f
#define TWO_PI 6.2831853072f

// Globals that we use as macros, since C++ won't let us see the
//      value of a macro in the debugger
static const f32 gBaseTileSideM = 1.4f;
static const f32 gBaseTileSidePx = 64.0f;
static const f32 gTilesInWorldY = 221.0f;
static const f32 gTilesInWorldX = 393.0f;
static const size_t gTotalTilesInWorld = (size_t)(gTilesInWorldY * gTilesInWorldX);
static const size_t gTileValuesAllocSize = ((gTotalTilesInWorld * sizeof(s32) / Kilobytes(1)) + 1) * Kilobytes(1);
static const f32 gMetersInWorldY = gBaseTileSideM * gTilesInWorldY;
static const f32 gMetersInWorldX = gBaseTileSideM * gTilesInWorldX;
static const s32 gEasyFontMaxCharacterSizeInBytes = 300;
static const s32 gMaxUndoSteps = 100;
static const s32 gMaxAnimationCels = 10;
static const s32 gMaxAnimationsPerFacing = 10;
static const s32 gStringLen = 255;
static const s32 gNullStringLen = gStringLen + 1;

// Platform services
static debug_platform_get_file_size *fpGetFileSize;
static debug_platform_free_file_memory *fpFreeFileMemory;
static debug_platform_read_entire_file *fpReadEntireFile;
static debug_platform_write_entire_file *fpWriteEntireFile;
static debug_platform_get_file_write_time *fpGetFileWriteTime;
static debug_platform_get_dir_write_time *fpGetDirWriteTime;
static debug_platform_get_list_of_dir_contents *fpGetListOfDirContents;
static debug_platform_read_file_into *fpReadFileInto;
static debug_platform_get_file_path_from_dialog *fpGetFilePathFromDialog;
static debug_output *fpDebugOutput;
static debug_read_cpu_timer *fpReadCpuTimer;
static platform_show_message_box *fpShowMessageBox;
static platform_assert_failed *fpAssertFailed;

static void
Report(const char *pFormat, ...)
{
    char Message[1024];

    va_list Args;
    va_start(Args, pFormat);
    vsnprintf(Message, sizeof(Message), pFormat, Args);
    va_end(Args);

    fpDebugOutput("%s", Message);
    fpShowMessageBox("Tufty", Message);
}

#define ReportAndReturnZero(...) \
    do { \
        Report(__VA_ARGS__); \
        return 0; \
    } while (0)

static void
InitializeArena(arena *Arena, u8 *Start, size_t Size)
{
    Arena->pBase = Start;
    Arena->Size = Size;
    Arena->Used = 0;
}

static void
ResetArena(arena *Arena)
{
    memset(Arena->pBase, 0, Arena->Size);
    Arena->Used = 0;
}

static size_t
GetBytesToNextAlignment(arena Arena, size_t Alignment)
{
    if (Alignment == 0) {
        return 0;
    }
    size_t BytesToNextAlignment = 0;
    size_t ResultPointer = (size_t)Arena.pBase + Arena.Used;
    size_t AlignmentMask = Alignment-1;
    
    if (ResultPointer & AlignmentMask) {
        BytesToNextAlignment = Alignment - (ResultPointer & AlignmentMask);
    }

    assert(BytesToNextAlignment < Alignment);

    return BytesToNextAlignment;
}

static void *
ArenaPush_(arena *Arena, size_t NumBytes, size_t Alignment)
{
    if (Alignment > 0 && Alignment < 4) {
        Alignment = 16;
    }
    size_t BytesToNextAlignment = GetBytesToNextAlignment(*Arena, Alignment);
    size_t NumBytesWithAlignment = NumBytes + BytesToNextAlignment;
    Assert(Arena->Used+NumBytesWithAlignment <= Arena->Size);
    void *Result = Arena->pBase + Arena->Used + BytesToNextAlignment;
    Arena->Used += NumBytesWithAlignment;

    return Result;
}

static void *
ArenaPushZero_(arena *Arena, size_t NumBytes, size_t Alignment)
{
    if (Alignment > 0 && Alignment < 4) {
        Alignment = 16;
    }
    size_t BytesToNextAlignment = GetBytesToNextAlignment(*Arena, Alignment);
    size_t NumBytesWithAlignment = NumBytes + BytesToNextAlignment;
    assert(Arena->Used+NumBytesWithAlignment <= Arena->Size);
    void *Result = Arena->pBase + Arena->Used + BytesToNextAlignment;
    memset(Result, 0, NumBytesWithAlignment);
    Arena->Used += NumBytesWithAlignment;

    return Result;
}

#if 0

#define PushArray(Arena, Type, Count) (Type *)ArenaPush_((Arena), sizeof(Type) * (Count), alignof(Type))
#define PushArrayZero(Arena, Type, Count) (Type *)ArenaPushZero_((Arena), sizeof(Type) * (Count), alignof(Type))
#define PushStruct(Arena, Type) (Type *)ArenaPush_((Arena), sizeof(Type), alignof(Type))
#define PushStructZero(Arena, Type) (Type *)ArenaPushZero_((Arena), sizeof(Type), alignof(Type))
#define PushPackedArray(Arena, Type, Count) (Type *)ArenaPush_((Arena), sizeof(Type) * (Count), 0)
#define PushPackedArrayZero(Arena, Type, Count) (Type *)ArenaPushZero_((Arena), sizeof(Type) * (Count), 0)
#define PushPackedStruct(Arena, Type) (Type *)ArenaPush_((Arena), sizeof(Type), 0)
#define PushPackedStructZero(Arena, Type) (Type *)ArenaPushZero_((Arena), sizeof(Type), 0)
#define GetByteCountForTypedArray(Type, Num) (sizeof(Type) * (Num))

#else

#define PushArray(Arena, Type, Count) (Type *)ArenaPushZero_((Arena), sizeof(Type) * (Count), alignof(Type))
#define PushStruct(Arena, Type) (Type *)ArenaPushZero_((Arena), sizeof(Type), alignof(Type))
#define PushPackedArray(Arena, Type, Count) (Type *)ArenaPushZero_((Arena), sizeof(Type) * (Count), 0)
#define PushPackedStruct(Arena, Type) (Type *)ArenaPushZero_((Arena), sizeof(Type), 0)
#define GetByteCountForTypedArray(Type, Num) (sizeof(Type) * (Num))

#endif

static void
InitSubArena(arena *pSubArena, arena *pSourceArena, size_t Size)
{
    pSubArena->Size = Size;
    pSubArena->pBase = PushArray(pSourceArena, u8, Size);
    pSubArena->Used = 0;
}

union rgb_color
{
    f32 Channels[4];
    struct
    {
        f32 R, G, B, A;
    };
};

struct hsv_color
{
    f32 H, S, V;
};

struct fading_text
{
    char *Text;
    f32 X, Y;
    u64 FrameCount, FrameDuration;
};

struct bitmap
{
    // This is the entire bitmap file, including the header
    buffer Buffer;

    // Where the pixels actually live. Just a pointer into
    //      the buffer Buffer above where the pixels start.
    u8 *Pixels;
    int Height, Width, BytesPerPixel, Pitch;
};

enum facing
{
    EAST,
    NORTH,
    WEST,
    SOUTH
};

enum wait_state
{
    NOTHING,
    WAITING,
    READY_TO_RELOAD,
    RELOADED
};

struct reload_state
{
    enum wait_state WaitState;
    int WaitedFrames;
    u64 LastWriteTime;
};

static int
WriteFormatStringToBuffer(char *pBuf, int BufSize, const char *pFormat, va_list Args)
{
    int BytesWritten = vsnprintf(pBuf, BufSize, pFormat, Args);
    assert(BytesWritten > 0); // Assume we never want to write an empty string
    assert(BytesWritten <= BufSize);
    return BytesWritten;
}

struct meta_bitmap
{
    char FilePath[gNullStringLen];
    reload_state ReloadState;
    bitmap Bitmap;

    bool 
    IsEmpty(void) 
    {
        if (FilePath[0] == 0) {
            return(true);
        }
        else {
            return(false);
        }
    }

    bool 
    IsMissing(void) 
    {
        if (FilePath[0] != 0 && Bitmap.Buffer.Size == 0) {
            return(true);
        }
        else {
            return(false);
        }
    }

    bool 
    IsPresent(void) 
    {
        if (FilePath[0] != 0 && Bitmap.Buffer.Size > 0 && Bitmap.Buffer.Data) {
            return(true);
        }
        else {
            return(false);
        }
    }

};

struct found_filepath
{
    char FilePath[gNullStringLen];
    b32 LoadedYet;
};

b32
DoFilePathsMatch(char *A, char *B) {
    if(strncmp(A, B, gNullStringLen) == 0) {
        return(true);
    }
    else {
        return(false);
    }
}

struct arr_meta_bitmap
{
    int Capacity; // This is the max number of values it can hold, not the current number it's holding
    meta_bitmap *Data;
    arena PixelsArena;

    int
    GetFirstEmptySlot(void)
    {
        for (int i = 1; i < Capacity; ++i) {
            meta_bitmap *pCheck = Get(i);
            if (pCheck->IsEmpty()) {
                return i;
            }
        }
        return 0;
    }

    int 
    Add(char *AddFilePath)
    {
        int Slot = GetFirstEmptySlot();
        if (Slot) {
            Data[Slot] = {};
            snprintf(Data[Slot].FilePath, strlen(AddFilePath)+1, "%s", AddFilePath);
            return Slot;
        } 
        else {
            return 0;
        }
    }

    meta_bitmap *
    Get(int Idx) const
    {
        if(Idx > 0 && Idx < Capacity) {
            return (Data + Idx);
        } 
        else {
            return (Data + 0);
        }
    }

    void
    SetEmpty(int Idx) 
    {
        Assert(Idx >= 0);
        if (Idx < Capacity) {
            Data[Idx] = {};
        }
    }

    int
    FindByFilePath(char *SearchFilePath)
    {
        if(SearchFilePath[0] != 0) {
            for(int Idx = 1; Idx < Capacity; ++Idx) {
                if(DoFilePathsMatch(Data[Idx].FilePath, SearchFilePath)) {
                    return(Idx);
                }
            }
        }
        return(0);
    }

    int
    CountNonEmptySlots(void)
    {
        int Count = 0;
        for (int Idx = 1; Idx < Capacity; ++Idx) {
            if (Data[Idx].IsEmpty() == false) {
                ++Count;
            }
        }
        return(Count);
    }

    void
    FullClear(void)
    {
        for (int Slot = 1; Slot < Capacity; ++Slot) {
            Data[Slot] = {};
        }
    }

    void
    ClearButLeaveFilePaths(void) 
    {
        for (int Slot = 1; Slot < Capacity; ++Slot) {
            Data[Slot].ReloadState.LastWriteTime = 0;
            Data[Slot].ReloadState.WaitState = NOTHING;
            Data[Slot].ReloadState.WaitedFrames = 0;
            Data[Slot].Bitmap = {};
        }
    }

    void
    UpdateBitmapList(found_filepath *pOsFilePaths, int NumOsFilePaths)
    {
        // Identify filepaths whose bitmaps were previously in the game, and are still in the game.
        //      If so, found_filepath->LoadedYet = true, and we don't add this bitmap
        //      to the array in the list below
        for (int Slot = 1; Slot < Capacity; ++Slot) {
            for (int OsIdx = 0; OsIdx < NumOsFilePaths; ++OsIdx) {
                if (DoFilePathsMatch(Data[Slot].FilePath, pOsFilePaths[OsIdx].FilePath)) {
                    pOsFilePaths[OsIdx].LoadedYet = true;
                    break;
                }
            }
        }

            // Add any OsFilePaths that were not in the game yet to the list
        for (int OsIdx = 0; OsIdx < NumOsFilePaths; ++OsIdx) {
            if (!pOsFilePaths[OsIdx].LoadedYet) {
                int AddedIdx = Add(pOsFilePaths[OsIdx].FilePath);
                if(AddedIdx == 0) {
                    fpDebugOutput("Error: In %s, couldn't add OSFilePath %s because would have \
                                overflowed bitmaps list", __func__, pOsFilePaths[OsIdx].FilePath);
                }
                else {
                    pOsFilePaths->LoadedYet = true;
                }
            }
        }

        // For every slot in the array that contains a filepath, try to get its size.
        //      If the Os gives us a size, store that size in the bitmap and give it a buffer.
        //      If it doesn't, size remains zero and future pIt->IsPresent() calls will
        //      return false.
        for (int Slot = 0; Slot < Capacity; ++Slot) {
            meta_bitmap *pIt = Get(Slot);
            if (!pIt->IsEmpty()) {
                size_t Size = fpGetFileSize(pIt->FilePath);
                if (Size) {
                    pIt->Bitmap.Buffer.Size = Size;
                    pIt->Bitmap.Buffer.Data = PushArray(&PixelsArena, u8, Size);
                    pIt->ReloadState.WaitState = READY_TO_RELOAD;
                }
            }
        }
    }   

    bool
    IsNilBitmap(meta_bitmap *pToCheck) const
    {
        bool Result = (pToCheck - Data == 0);
        return Result;
    }
};

struct tile_map
{
    reload_state ReloadState;
    arr_meta_bitmap TileTypes;
    arena TileValuesArena;
    s32 *pTileValues;
};

struct menu_bitmap
{
    v2f TileMin;
    v2f TileMax;
    int FacingIdx;
    int Slot;
    b32 DrawThis;
};

#pragma pack(push, 1)
struct bitmap_header
{
    char Signature[2];
    u32 FileSize;
    u8 Reserved[4];
    u32 DataOffset;
    u32 HeaderSize;
    s32 Width;
    s32 Height;
    u16 Planes;
    u16 BitsPerPixel;
    u32 Compression;
    u32 CompressedImageSize;
    u32 XPixelsPerMeter;
    u32 YPixelsPerMeter;
    u32 ColorsUsed;
    u32 ImportantColors;
    // NOTE(Aaron): May need to adopt alpha and RGB masks fields from Beaver at some point, but
    //      for now we don't use.
};

struct saved_project
{
    char MagicNumber[4];
    s32 VersionNumber;
    s32 TilesInWorldX;
    s32 TilesInWorldY;
    s32 MetaBitmapSize;
    s32 TileTypesArraySize;
    s32 TileTypesArrayOffset;
    s32 TileValuesArrayOffset;
};
#pragma pack(pop)


static void
ParseBitmapHeader(bitmap *Bitmap)
{
    bitmap_header *Header = (bitmap_header *)Bitmap->Buffer.Data;
    assert(Header->BitsPerPixel == 32);
    assert(Header->Height != 0);
    if (Header->Height > 0) {
        Bitmap->Pixels = Bitmap->Buffer.Data + Header->DataOffset + ((Header->Height - 1) * (Header->Width * BPP));
        Bitmap->Pitch = -(Header->Width * BPP);
        Bitmap->Height = Header->Height;
    }
    else {
        Bitmap->Pixels = Bitmap->Buffer.Data + Header->DataOffset;
        Bitmap->Pitch = Header->Width * BPP;
        Bitmap->Height = -Header->Height;
    }
    Bitmap->Width = Header->Width;
}

static void
ParseBitmapHeader_(bitmap *Bitmap)
{
    bitmap_header *Header = (bitmap_header *)Bitmap->Buffer.Data;
    assert(Header->BitsPerPixel == 32);
    assert(Header->Height > 0);
    Bitmap->Pixels = Bitmap->Buffer.Data + Header->DataOffset;
    Bitmap->Pitch = Header->Width * BPP;
    Bitmap->Height = Header->Height;
    Bitmap->Width = Header->Width;
}

struct facing_bitmaps
{
    reload_state ReloadState;
    int DrawThis;
    arr_meta_bitmap MetaBitmaps;
};

struct animation
{
    char FilePath[gNullStringLen];
    bitmap Cels[gMaxAnimationCels];
    int MsForCels[gMaxAnimationCels];
};

struct arr_animation
{
    animation Animations[gMaxAnimationsPerFacing];
    arena *pContainingArena;
};

struct animation_state
{
    int CurrAnimationIdx;
    int CurrCelIdx;
    f32 MsInCurrCel;
};

struct player
{
    v2f Pos;
    v2f Velo;
    int IsFacing;
    int OldFacing;
    b32 TryingToMove;
    arena AnimationsArena;
    animation_state AnimationState;
    facing_bitmaps FacingBitmaps[4];
    arr_animation FacingAnimationArray[4];
};

enum mouse_mode
{
    IDLE,
    CONSUMED,
    PAINTING
};

struct cursor_state
{
    mouse_mode PrimaryMode;
    mouse_mode SecondaryMode;
    v2f ThisFrameCoords;
    v2f LastFrameCoords;
    f32 HoverTime;
    int HeldFacingIdx;
    int HeldSlot;
};

enum which_editor
{
    NO_EDITOR = 0,
    TILE,
    PLAYER
};

struct undo_step
{
    s32 *TileValues;
};

struct undo_state
{
    arena SingleFrameUndoArena;
    arena UndoStepsArena;
    int HeadIdx;
    int CurrIdx;
    undo_step *UndoStepsArr[gMaxUndoSteps];
};

struct string
{
    size_t Len;
    char *Data;
};

struct key_pressed_notification_string
{
    string String;
    f32 Elapsed, Duration;
};

struct debug_strings
{
    // Important assumptions:
    //      Slot 0 is always empty
    //      All strings are stored null-term so that we can work with 
    //          stb_easy_font, but string.Len does not count the null terminator.
    string FpsReadoutString;

    int AdHocCapacity;
    string *pAdHocStrings;
    int AdHocNextEmptySlot;

    int NotificationCapacity;
    key_pressed_notification_string *pNotificationStrings;

    void
    NewFramePrep(f32 dtForFrame) 
    {
        AdHocNextEmptySlot = 1;
        for (int i = 1; i < NotificationCapacity; ++i) {
            pNotificationStrings[i].Elapsed += dtForFrame;
        }
    }

    int
    PushAdHoc(arena *pArena, const char *pFormat, ...)
    {
        int Slot = 0;
        if (AdHocNextEmptySlot < AdHocCapacity) {
            Slot = AdHocNextEmptySlot++;
        }
        if (Slot) {
            // Assumption: Ad hoc strings are allowed to be up to gStringLen chars
            //      but we need the null terminator for working with stb easy font,
            //      so we use gNullStringLen, which is defined to be gStringLen + 1.
            pAdHocStrings[Slot].Data = PushArray(pArena, char, gNullStringLen);
            va_list Args;
            va_start(Args, pFormat);
            int BytesWritten = WriteFormatStringToBuffer(pAdHocStrings[Slot].Data, gNullStringLen, pFormat, Args);
            va_end(Args);
            pAdHocStrings[Slot].Len = BytesWritten - 1;

            return(Slot);
        }
        else {
            return 0;
        }
    }

    string *
    GetAdHocString(int Slot) 
    {
        if (Slot > 0 && Slot < AdHocCapacity) {
            return pAdHocStrings + Slot;
        }
        else {
            return pAdHocStrings + 0;
        }
    }

    b32
    IsAdHocStringValid(string *pToCheck)
    {
        // if pCheckThisAddress is the 0th index in
        //      the pStrings array it's not valid
        if (pToCheck == pAdHocStrings) {
            return false;
        }
        else {
            return true;
        }
    }

    int 
    PushNotification(f32 Duration, const char *pFormat, ...)
    {
        int Slot = 0;
        for (int i = 1; i < NotificationCapacity; ++i) {
            key_pressed_notification_string *pNotification = pNotificationStrings + i;
            if (pNotification->Elapsed >= pNotification->Duration) {
                pNotification->Elapsed = 0;
                pNotification->Duration = Duration;
                Slot = i;
                break;
            }
        }
        if (Slot) {
            va_list Args;
            va_start(Args, pFormat);
            int BytesWritten = WriteFormatStringToBuffer(pNotificationStrings[Slot].String.Data, gNullStringLen, pFormat, Args);
            va_end(Args);
            pNotificationStrings[Slot].String.Len = BytesWritten - 1;
            return Slot;
        }
        else {
            return 0;
        }
    }

    key_pressed_notification_string *
    GetNotification(int Slot)
    {
        if (Slot > 0 && Slot < NotificationCapacity) {
            return pNotificationStrings + Slot;
        }
        else {
            return pNotificationStrings + 0;
        }
    }

    b32
    IsNotificationStringValid(key_pressed_notification_string *pToCheck)
    {
        b32 Result = true;
        if (pToCheck == pNotificationStrings) {
            Result = false;
        }
        if (pToCheck->Elapsed > pToCheck->Duration) {
            Result = false;
        }
        return Result;
    }
};

struct fps_state
{
    f32 FpsSnaps[30];
    int PrintCounter;
};

struct camera_state
{
    b32 FreeMode;
    v2f Pos;
    v2f Velo;
};

struct editor_state
{
    which_editor WhichEditor;
    cursor_state CursorState;
    undo_state UndoState;
    fps_state FpsState;
    debug_strings DebugStrings;
    camera_state CameraState;
};

struct game_state
{
    random_series RandomSeries;
    arena WorldArena;
    arena FailBitmapsArena;
    meta_bitmap *pBagel;
    editor_state EditorState;
    tile_map TileMap;
    player Player;
    s32 ZoomLevel;
};

static b32
IsInRect(v2f Point, v2f RectMin, v2f RectMax)
{
    b32 Result = ( (Point.X >= RectMin.X) &&
                   (Point.Y >= RectMin.Y) &&
                   (Point.X < RectMax.X) &&
                   (Point.Y < RectMax.Y) );
    return Result;
}

// for interacting with stb easyfont
struct vertex
{
    f32 X, Y, Z;
    u32 Color;
};

struct quad
{
    vertex TopLeft, TopRight, BottomRight, BottomLeft;
};

// global variables
static meta_bitmap *gpBagel;
static game_controller_input *gpKeyboardController;
static dev_keys *gpDevKeys;
static game_mouse_input *gpMouse;
static v2f gMousePx;
static b32 gFreeCameraIsActive;

// libraries
#define CUTE_ASEPRITE_IMPLEMENTATION
#include "cute_aseprite.h"
#include "stb_easy_font.h"

// headers
#include "render.h"
#include "bitmap.h"
#include "animation.h"
#include "undo.h"
#include "tile.h"
#include "draw.h"
#include "serialize.h"
