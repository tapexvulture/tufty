#pragma once
#include "tufty.h"

static int
GetCanonUndoIndex(int OriginIdx, int Step)
{
    assert(Step == 1 || Step == -1);

    // This is a ring buffer that allows the undo index to be incremented and decremented. 
    // An example to follow as we compute this:
    //      MAX_UNDO_STEPS is 5, so valid slots are 0 through 4 
    //      OriginIdx is 0 
    //      Step is -1
    int Result = ((OriginIdx + Step) % MAX_UNDO_STEPS); // e.g. Using the sample numbers above: 
                                                        //      Result = ((0 - 1) % 5) = -1 % 5 = -1

    // In C++, the result of the expression (Dividend % Divisor) takes the sign of Dividend, 
    //      so if (CurrIdx + step) in the line above evals to negative, 
    //      we add max undo steps again to make it positive.
    Result += MAX_UNDO_STEPS; // e.g. -1 += 5; Result is now 4

    // Wrap values that now exceed the ring buffer size
    Result %= MAX_UNDO_STEPS;

    return Result;

    // Another example, with a non-negative number
    //      OriginIdx = 3
    //      Step = 1
    //
    // int Result = ((3 + 1) % 5) = 4
    // Result += MAX_UNDO_STEPS is 4 += 5; Result is now 9
    // Result %= MAX_UNDO_STEPS is 9 %= 5; Result is now 4.
}

static undo_step **
ReadUndoStep(undo_state *pUndoState, int Idx)
{
    undo_step **ppResult = &pUndoState->UndoStepsArr[Idx];
    return ppResult;
}

static void
WriteUndoStep(undo_step *pWriteHere, const s32 *pTileValues)
{
    memcpy(pWriteHere->TileValues, pTileValues, (mem_idx)gTilesInWorldNumBytes);
}

static undo_step *
PushNewUndoStep(arena *pArena)
{
    // The returned struct will have a valid TileValues pointer but 
    //      will not have any values in the array; caller must copy these in
    undo_step *pNew = PushStruct(pArena, undo_step);
    pNew->TileValues = PushArray(pArena, s32, (mem_idx)gTotalTilesInWorld);
    return pNew;
}

static void
IncrementUndoHead(undo_state *pUndoState, undo_step ToPush)
{
    int NewIdx = GetCanonUndoIndex(pUndoState->HeadIdx, 1);
    undo_step **ppPushHere = ReadUndoStep(pUndoState, NewIdx);
    if (*ppPushHere == nullptr) {
        *ppPushHere = PushNewUndoStep(&pUndoState->UndoStepsArena);
    }
    WriteUndoStep(*ppPushHere, ToPush.TileValues);
    pUndoState->HeadIdx = NewIdx;
    pUndoState->CurrIdx = NewIdx;
}

static b32
IsUndoStepValid(undo_state *pUndoState, int ProspectiveStep)
{
    undo_step **ppCheck = ReadUndoStep(pUndoState, ProspectiveStep);
    if (*ppCheck == nullptr ||                            
        ProspectiveStep == pUndoState->HeadIdx) {
            return false;
    }
    else {
        return true;
    }
}

static b32
IsRedoStepValid(undo_state *pUndoState, int ProspectiveStep)
{
    undo_step **ppCheck = ReadUndoStep(pUndoState, ProspectiveStep);
    if (*ppCheck == nullptr || 
        ProspectiveStep == (pUndoState->HeadIdx)+1 ) {
            return false;
    }
    else {
        return true;
    }
}

static b32
ShouldPushUndoStep(undo_step LastFrameState, undo_step ThisFrameState)
{
    for (int TileIdx = 0; TileIdx < gTotalTilesInWorld; ++TileIdx) {
        if (LastFrameState.TileValues[TileIdx] != ThisFrameState.TileValues[TileIdx]) {
            return true;
        }
    }
    return false;
}

static undo_step *
UndoRedoAndGetTheStep(undo_state *pUndoState, int NewUndoStepIdx)
{
    pUndoState->CurrIdx = NewUndoStepIdx;
    return pUndoState->UndoStepsArr[NewUndoStepIdx];
}

static void
UpdateTilemapAfterEditorExit(tilemap *pTilemap, undo_step UndoStepToCopy)
{
    memcpy(pTilemap->TileValues, UndoStepToCopy.TileValues, gTilesInWorldNumBytes);
}
