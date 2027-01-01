// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_tape.c
//      Purpose :   The tape deck : .k7 and .cin files, read and written as the ROM's cassette code hears them.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A file is what was on the tape, without its timing : records, each a count (0 is 256) and that many bytes. A program is
//      blocks. Each has a record of 5 bytes, the address (2), the length (2) and a flag, and then for a flag of
//
//          $FF     its data, in records of up to 256
//          $FE     a record of one byte, which the ROM fills that memory with
//          $FD     nothing : it is the end
//
//      On the tape each bit is a cycle of the signal, and the hardware turns over bit 7 of $3000 for each. How long it was, by
//      the counter in the other bits, says what it is : 8 lines a 0, 16 a 1, and 27 the leader, which is before every record (these
//      are what the ROM writes). So this has nothing to do but wait so many lines, and turn the bit over.
//
//      The leader is as long as the ROM needs : at the start, and where the motor has been off, more than the 356 cycles that it
//      looks for ; after a fill, as long as that takes it ; and otherwise a few.
//
//      Files from other programs differ, so the blocks are followed as a file is read. Some start with the leader as bytes ($00,
//      then $FF), which is skipped. In one (Le Pendu) a record runs into the next header, so it is cut short there.
//
//      What a program writes is timed in the same way, and made into records again. They go on the end of a file of their own,
//      when the motor stops, and never on the tape that is in, so nothing can be lost.
//

#include <stdlib.h>
#include <string.h>
#include "interact_module.h"
#include "common_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define SAVES           "/saves.k7"
#else
#define SAVES           "/software/interact/saves.k7"                               // (The rest of the card is for other things.)
#endif

#define CELL_0          (8)                                                         // Lines
#define CELL_1          (16)
#define CELL_LEADER     (27)
#define ONE_FROM        (13)                                                        // What the ROM takes them for :
#define LEADER_FROM     (21)                                                        // RECNT
#define GAP_FROM        (33)

#define WRITING_LINES   (2000)                                                      // It has stopped, after so many with nothing

#define LEADER_START    (600)                                                       // Cycles
#define LEADER_RECORD   (8)
#define LEADER_FILL     (24)                                                        // and one for each
#define FILL_BYTES      (64)                                                        // bytes that the ROM fills

#define HEADER_SIZE     (5)
#define FLAG_DATA       (0xFF)
#define FLAG_FILL       (0xFE)
#define FLAG_END        (0xFD)
#define MAX_SIZE        (0x100000)                                                  // Of a file
#define MAX_WRITTEN     (0x10000)                                                   // Kept, until the motor stops

typedef struct {
    uint32_t offset;                                                                // Of its first byte, in the file
    uint16_t count;                                                                 // 1-256
    uint16_t leader;                                                                // Cycles before it
} RECORD;

static char tapeName[FS_MAXFILENAMESIZE+1] = "";
static uint8_t *image = NULL;                                                       // The file
static RECORD *records = NULL;
static int recordCount = 0;

static bool motor = false;
static int record = 0;                                                              // The one being read
static int leaderLeft = 0;                                                          // Cycles
static int bitsDone = 0;                                                            // Of the record, its count as well
static int linesLeft = 0;                                                           // Of this cycle
static bool signal = false;                                                         // Bit 7 of $3000

static uint8_t *written = NULL;                                                     // Records written since the motor started
static int writtenSize = 0;                                                         // Those that are whole
static uint32_t lastRise = 0;                                                       // The line it was on
static bool isWriting = false;                                                      // It has seen a leader
static int inBits = -1;                                                             // Of the record so far, -1 none

// *******************************************************************************************
//
//                                      Reading a file
//
// *******************************************************************************************

static bool _IsHeader(const uint8_t *p,int size) {
    return size > HEADER_SIZE && p[0] == HEADER_SIZE && p[HEADER_SIZE] >= FLAG_END;
}

static bool _AddRecord(int offset,int count,int leader) {
    if ((recordCount & 255) == 0) {
        RECORD *more = realloc(records,(recordCount + 256) * sizeof(RECORD));
        if (more == NULL) return false;
        records = more;
    }
    records[recordCount++] = (RECORD){ offset,count,leader };
    return true;
}

/**
 * @brief      Find the records of a file.
 *
 * @return     false if it has none, or there is no memory for them
 */
static bool _FindRecords(int size) {
    int at = 0,leader = LEADER_START,left = 0;                                      // (left : bytes of this block to come)
    recordCount = 0;
    if (!_IsHeader(image,size)) {                                                   // The leader, as bytes
        while (at < size && !_IsHeader(image + at,size - at)) at++;
        if (at == size) at = 0;                                                     // It isn't a program. It may still be data
    }
    while (at < size) {
        int count = image[at] == 0 ? 256 : image[at];
        const uint8_t *p = image + at + 1;
        if (at + 1 + count > size) break;                                           // Cut off, or something else
        if (left > 0) {
            if (count > left) for (int n = left;n < count;n++) if (_IsHeader(p + n,size - at - 1 - n)) { count = n;break; }
            if (!_AddRecord(at + 1,count,leader)) return false;
            left -= count;leader = LEADER_RECORD;
        } else {
            if (!_AddRecord(at + 1,count,leader)) return false;
            leader = LEADER_RECORD;
            if (_IsHeader(p - 1,count + 1) && count == HEADER_SIZE) {
                const int length = p[2] | (p[3] << 8);
                if (p[4] == FLAG_END) leader = LEADER_START;                        // Another program may follow
                if (p[4] == FLAG_DATA) left = length;
                if (p[4] == FLAG_FILL && at + 7 < size) {                           // Its one byte
                    if (!_AddRecord(at + 7,1,leader)) return false;
                    at += 2;leader = LEADER_FILL + length / FILL_BYTES;
                }
            }
        }
        at += 1 + count;
    }
    return recordCount > 0;
}

void IFCTapeRewind(void) {
    record = bitsDone = 0;
    leaderLeft = (recordCount > 0) ? records[0].leader : 0;
    linesLeft = CELL_LEADER;
}

static void _TakeOut(void) {
    free(image);free(records);
    image = NULL;records = NULL;recordCount = 0;tapeName[0] = '\0';
    IFCTapeRewind();
}

/**
 * @brief      Put a tape in, at its start.
 *
 * @param[in]  name  The file. NULL or "" for none
 *
 * @return     false if it can't be used. The deck is then empty
 */
bool IFCTapeInsert(const char *name) {
    char file[FS_MAXFILENAMESIZE+1];
    snprintf(file,sizeof(file),"%s",name == NULL ? "" : name);                      // (It may be tapeName itself.)
    _TakeOut();
    if (file[0] == '\0') return true;
    int32_t h = STGIsAvailable() ? FSOpenMode(file,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    bool ok = size > 0 && size <= MAX_SIZE && (image = malloc(size)) != NULL;
    if (ok) ok = FSRead(h,image,size) == size;
    FSClose(h);
    if (!ok || !_FindRecords(size)) { _TakeOut();return false; }
    strcpy(tapeName,file);
    IFCTapeRewind();
    return true;
}

const char *IFCTapeName(void) { return tapeName; }
int IFCTapePosition(void) { return recordCount == 0 ? 0 : record * 100 / recordCount; }

// *******************************************************************************************
//
//                                  The signal, a line at a time
//
// *******************************************************************************************

/**
 * @brief      The next cycle : how many lines it is.
 */
static int _NextCycle(void) {
    if (leaderLeft > 0) { leaderLeft--;return CELL_LEADER; }
    const RECORD *r = &records[record];
    const int n = bitsDone >> 3,byte = (n == 0) ? r->count & 0xFF : image[r->offset + n - 1];
    const int cell = ((byte >> (bitsDone & 7)) & 1) ? CELL_1 : CELL_0;
    if (++bitsDone == (r->count + 1) * 8) {
        bitsDone = 0;record++;
        if (record < recordCount) leaderLeft = records[record].leader;
    }
    return cell;
}

bool IFCTapeLine(void) {
    if (!motor || isWriting || --linesLeft > 0) return signal;                      // (Writing doesn't move the one that is in.)
    if (record >= recordCount && linesLeft < 0) { linesLeft = 0;return signal; }    // Nothing more on it
    signal = !signal;                                                               // The end of a cycle
    linesLeft = (record < recordCount) ? _NextCycle() : 0;
    return signal;
}

/**
 * @brief      Is there something to wait for ?
 */
bool IFCTapeIsTurning(void) {
    if (isWriting) return motor && IFCLines() - lastRise < WRITING_LINES;
    return motor && (record < recordCount || linesLeft > 0);
}

// *******************************************************************************************
//
//                                          Writing
//
// *******************************************************************************************

/**
 * @brief      Put what has been written on the end of the file for it.
 */
static void _Save(void) {
    #ifndef RUNTIME
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory("/software/interact");
    #endif
    int32_t h = STGIsAvailable() ? FSOpenMode(SAVES,FSMODE_WRITE | FSMODE_APPEND) : -1;
    if (h < 0) { LOG("Can't write %s",SAVES);return; }
    const bool ok = FSWrite(h,written,writtenSize) == writtenSize;
    if (FSClose(h) < 0 || !ok) LOG("Can't write %s",SAVES);
    else LOG("Written on %s : %d bytes",SAVES,writtenSize);
}

/**
 * @brief      Bit 7 of $1000 has changed. A cycle is from one rise to the next.
 */
void IFCTapeWrite(bool level) {
    if (!motor || !level) return;
    const uint32_t now = IFCLines(),length = now - lastRise;
    lastRise = now;
    if (length >= GAP_FROM) { inBits = -1;return; }
    if (length >= LEADER_FROM) { isWriting = true;inBits = 0;return; }              // (Half a record is lost.)
    if (inBits < 0) return;
    if (written == NULL) written = malloc(MAX_WRITTEN);
    const int at = writtenSize + (inBits >> 3);
    if (written == NULL || at >= MAX_WRITTEN) { inBits = -1;return; }
    if ((inBits & 7) == 0) written[at] = 0;
    if (length >= ONE_FROM) written[at] |= 1 << (inBits & 7);
    inBits++;
    if (inBits < 16 || (inBits & 7) != 0) return;
    const int count = written[writtenSize] == 0 ? 256 : written[writtenSize];
    if ((inBits >> 3) == count + 1) { writtenSize += count + 1;inBits = -1; }       // It is all there
}

void IFCTapeSetMotor(bool on) {
    if (on == motor) return;
    motor = on;
    if (on) {
        if (leaderLeft > 0 && leaderLeft < LEADER_START) leaderLeft = LEADER_START; // The ROM looks for a long one
        if (linesLeft <= 0) linesLeft = CELL_LEADER;
        writtenSize = 0;isWriting = false;inBits = -1;lastRise = IFCLines();
        return;
    }
    if (writtenSize > 0) _Save();
    free(written);written = NULL;writtenSize = 0;isWriting = false;
}
