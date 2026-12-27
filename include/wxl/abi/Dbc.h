// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.dbc service: the game's own tables (the .dbc files of the 3.3.5a client), as the client holds them in memory, in
// its language. Read only. The core publishes it: always on a 32-bit client, on a 64-bit one when the client gives its rows.
// The same table, the same names and the same columns on both. The .db2 files of newer clients are wxl.db2, whose tables may
// have the same name and other columns.

#ifndef WXL_DBC_API_H
#define WXL_DBC_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_DBC_API_NAME    "wxl.dbc"
#define WXL_DBC_API_VERSION 1

/// No such row, no such column.
#define WXL_DBC_NONE 0xFFFFFFFFu

/// A table, opaque: good for the process, on any thread, and the same at each Open.
typedef const struct WXL_DbcTableData* WXL_DbcTable;

/// A row is at a place, from 0 to RowCount - 1, in the order of the file. A place and a text hold until the client ends on a
/// 64-bit client. On a 32-bit one an extension may replace the rows of a table: the rows are looked for again at each call,
/// what a call answers is good until the caller returns to the client, and the id of a row is the thing to keep. There a table
/// may also have more rows than its file, those an extension added: a 64-bit client has the rows of the file alone.
///
/// A column is its number in the 3.3.5 file, from 0: each element of an array is a column of its own, and a localised text has
/// 17, one for each language and one for its flags, any of which gives the text in the language of the client, "" when the file
/// has none in that language. The flags cannot be read as a number.
///
/// The names of tables and columns come from the community definitions of WoWDBDefs, changed where these only number a column
/// or name it wrong: VehicleSeat alone, whose columns have the names of the next layout.
///
/// A handle that is none, a place or a column there is not, a column of another type: the call answers 0, null or
/// WXL_DBC_NONE, and reads nothing.
///
/// From the client's main thread. A 64-bit client answers on any thread.
typedef struct WXL_DbcApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The table named `name`, that of its file without folder and ending ("Spell"), in either case. Opens no file and has
    /// nothing to give back. @return NULL with the reason in errorBuf (which may be NULL): no such table, or the client has not
    /// read it yet. It reads its tables before its login screen; a 32-bit one DeclinedWord and DeclinedWordCases at the first
    /// word it declines, which most languages never ask for.
    WXL_DbcTable(__cdecl* Open)(const char* name, char* errorBuf, size_t errorBufSize);

    uint32_t(__cdecl* RowCount)(WXL_DbcTable table);
    /// The smallest and the largest id of a row; both 0 without rows.
    int32_t(__cdecl* LowestId)(WXL_DbcTable table);
    int32_t(__cdecl* HighestId)(WXL_DbcTable table);

    /// The place of the row of an id, the last one when several have it; WXL_DBC_NONE when there is none, and for a row that an
    /// extension of a 32-bit client serves by its id alone, outside of the rows of the table.
    uint32_t(__cdecl* PlaceOf)(WXL_DbcTable table, int32_t id);
    /// The id of the row at a place. The client numbers the rows of some tables by their place, and the id is then the place:
    /// files without a column for it, such as ItemClass and ItemSubClass, and Cfg_Configs and WorldChunkSounds, whose column
    /// named ID is a value like another. 1, or 0 with `id` as it was.
    int(__cdecl* IdAt)(WXL_DbcTable table, uint32_t place, int32_t* id);

    /// The number of a column, to ask once and keep: by its name, case as written, and the element of an array, 0 for anything
    /// else. WXL_DBC_NONE for an unknown name and past the last element.
    uint32_t(__cdecl* Column)(WXL_DbcTable table, const char* name, uint32_t element);

    /// A whole number, to cast to int32_t where it is a signed one. A column of one byte is widened without its sign.
    uint32_t(__cdecl* Value)(WXL_DbcTable table, uint32_t place, uint32_t column);
    float(__cdecl* Float)(WXL_DbcTable table, uint32_t place, uint32_t column);
    /// "" for an empty text, NULL for a column that is not a text.
    const char*(__cdecl* Text)(WXL_DbcTable table, uint32_t place, uint32_t column);
} WXL_DbcApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_DBC_API_H */
