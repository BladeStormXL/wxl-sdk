#!/usr/bin/env luajit
-- SPDX-License-Identifier: GPL-3.0-or-later
-- Writes the core's catalogue of the 3.3.5a client's tables (the wxl.dbc service) from the community definitions:
--
--   luajit gen.lua --dbd <WoWDBDefs definitions folder> --core <core checkout> [--check]
--
--   <core>/src/runtime/dbc/Catalog.gen.cpp  the tables and their columns, by name: both clients
--   <core>/src/engine/dbc/Stores.gen.cpp    where the 32-bit client holds each one, and its records
--
-- The tables are the stores of WowClientDB<T> and WowClientDB_RLE<T> the offsets name (g_<table>DB), but those tables.lua
-- leaves out. The columns are those of the layout of build 12340. A record in memory has a member for each column in the
-- order of the file, a localised text being one pointer; its offsets are computed here, and held against the record of the
-- offsets where they have one. --check writes nothing and exits 1 when a file is not what the definitions give.

local here = (arg[0]:match("^(.*)[/\\]") or ".")
local BUILD = "3.3.5.12340"
local LANGUAGE_COLUMNS = 17

local function fail(...) io.stderr:write("dbc: ", string.format(...), "\n"); os.exit(1) end

local opts, i = {}, 1
while i <= #arg do
  local a = arg[i]
  if a == "--check" then opts.check = true; i = i + 1
  elseif (a == "--dbd" or a == "--core") and arg[i + 1] then opts[a:sub(3)] = arg[i + 1]; i = i + 2
  else io.stderr:write("dbc: unexpected argument ", a, "; see the head of gen.lua\n"); os.exit(2) end
end
if not (opts.dbd and opts.core) then io.stderr:write("dbc: --dbd and --core are required\n"); os.exit(2) end

local function read(path)
  local f = io.open(path, "rb")
  if not f then return nil end
  local text = f:read("*a")
  f:close()
  return (text:gsub("\r\n", "\n"))
end

local facts = dofile(here .. "/tables.lua")
local function set(list) local s = {}; for _, name in ipairs(list) do s[name] = true end; return s end
local absent, packed, numbered, late = set(facts.absent), set(facts.packed), set(facts.numbered), set(facts.late)

-- ---- the definitions --------------------------------------------------------------------------------------------------

local function number(build)
  local a, b, c, d = build:match("^(%d+)%.(%d+)%.(%d+)%.(%d+)$")
  if not a then fail("a build that is none: %s", build) end
  return ((a * 100 + b) * 100 + c) * 1000000 + d
end
local WANTED = number(BUILD)

--- Whether a line of builds ("3.0.1.8303-3.3.5.12340, 4.0.0.11792") covers the wanted one.
local function covers(line)
  for range in line:gmatch("[^,%s]+") do
    local first, last = range:match("^([%d%.]+)%-([%d%.]+)$")
    first, last = first or range, last or range
    if number(first) <= WANTED and WANTED <= number(last) then return true end
  end
  return false
end

--- The columns of one definition in the order of the file: { name, count, kind }, kind being one of KINDS.
local function definition(name)
  local text = read(opts.dbd .. "/" .. name .. ".dbd")
  if not text then return nil end
  local head, rest = (text .. "\n\n"):match("^COLUMNS\n(.-)\n\n(.*)$")
  if not head then fail("%s: no list of columns", name) end
  local types = {}
  for line in head:gmatch("[^\n]+") do
    local kind, column = line:match("^(%w+)%S*%s+([%w_]+)")
    types[column] = kind
  end
  local found
  for block in rest:gmatch("(.-)\n\n+") do
    local mine = false
    for builds in ("\n" .. block):gmatch("\nBUILD%s+([^\n]+)") do mine = mine or covers(builds) end
    if mine then
      if found then fail("%s: two layouts for %s", name, BUILD) end
      found = block
    end
  end
  if not found then return nil end
  local fields, joined = {}, {}
  for line in found:gmatch("[^\n]+") do
    if not line:match("^BUILD%s") and not line:match("^COMMENT%s") and not line:match("^LAYOUT%s") then
      local notes, said = line:match("^%$([%w,]+)%$(.*)$")
      said = (said or line):gsub("%s*//.*$", "")
      if not (notes and notes:find("noninline", 1, true)) then
        local column = said:match("^([%w_]+)")
        local bits, count = said:match("<u?(%d+)>"), tonumber(said:match("%[(%d+)%]")) or 1
        local kind = types[column] or fail("%s: %s has no type", name, tostring(column))
        local ours = (facts.columns[name] or {})[column]
        if joined[1] == column then
          -- One more element of the column before, which was given them all.
          table.remove(joined, 1)
          goto next
        end
        if joined[1] then fail("%s: %s comes where %s was to be joined", name, column, joined[1]) end
        if ours then
          column, kind, bits, ours.used = ours.name, ours.type, "32", true
          for _, more in ipairs(ours.joins or {}) do joined[#joined + 1], count = more, count + 1 end
        end
        if kind == "int" then
          kind = (bits == "32" and "Number") or (bits == "8" and "Byte") or fail("%s.%s: %s bits", name, column, tostring(bits))
        elseif kind == "float" then kind = "Float"
        elseif kind == "string" then kind = "Text"
        elseif kind == "locstring" then kind = "Localised"
        else fail("%s.%s: the type %s", name, column, kind) end
        if kind == "Localised" and count > 1 then fail("%s.%s: an array of localised texts", name, column) end
        fields[#fields + 1] = { name = column, count = count, kind = kind, id = notes and notes:find("id", 1, true) ~= nil }
      end
    end
    ::next::
  end
  if joined[1] then fail("%s: %s was to be joined, and is not there", name, joined[1]) end
  for column, ours in pairs(facts.columns[name] or {}) do
    if not ours.used then fail("%s: tables.lua names %s, which is no column of it", name, column) end
  end
  return fields
end

-- ---- the client's stores ------------------------------------------------------------------------------------------------

local offsets = here .. "/../../include/wxl/offsets"
local globals = read(offsets .. "/free/G.hpp") or fail("no %s/free/G.hpp", offsets)

-- A definition's name by its store's: g_spellDB is Spell. The names differ by case alone.
local names = {}
do
  local list = read(opts.dbd .. "/../manifest.json") or fail("no manifest.json beside %s", opts.dbd)
  for name in list:gmatch('"tableName"%s*:%s*"([%w_]+)"') do names[name:lower()] = names[name:lower()] or {}; table.insert(names[name:lower()], name) end
end

--- The size of the record and its members by offset, as the offsets give them; nil when they do not.
local function record(name)
  for _, spelt in ipairs(names[name:lower()]) do
    local text = read(offsets .. "/" .. spelt .. "Rec.hpp")
    local body = text and text:match("::fields%s*\n{\n(.-)\n}")
    if body then
      local out = { size = tonumber(body:match("kSize = (0x%x+)")), at = {} }
      for member, at, kind in body:gmatch("size_t ([%w_]+) = (0x%x+); // (%w+)") do out.at[tonumber(at)] = { member, kind } end
      return out
    end
  end
end

local WIDTH = { Number = 4, Float = 4, Text = 4, Localised = 4, Byte = 1 }
local MEMBER = { Number = { i32 = true, u32 = true }, Float = { f32 = true }, Text = { ptr = true }, Localised = { ptr = true },
                 Byte = { u8 = true, i8 = true } }

local tables = {}
for store in globals:gmatch("uintptr_t (g_[%w_]+DB) = 0x") do
  local lower = store:match("^g_(.*)DB$"):lower()
  local name, fields
  for _, spelt in ipairs(names[lower] or fail("no definition for %s", store)) do
    fields = definition(spelt)
    if fields then name = spelt; break end
  end
  if not name then fail("no layout of %s for %s", BUILD, store) end
  if absent[name] then absent[name] = "seen"
  else
    local t = { name = name, store = store, fields = fields, packed = packed[name], numbered = numbered[name], late = late[name],
                columns = 0, row = 0 }
    if packed[name] then packed[name] = "seen" end
    if numbered[name] then numbered[name] = "seen" end
    if late[name] then late[name] = "seen" end
    local at, seen = 0, {}
    for _, f in ipairs(fields) do
      if seen[f.name] then fail("%s: two columns named %s", name, f.name) end
      seen[f.name] = true
      local width = WIDTH[f.kind]
      at = math.ceil(at / width) * width
      f.column, f.offset = t.columns, at
      at = at + width * f.count
      t.columns = t.columns + (f.kind == "Localised" and LANGUAGE_COLUMNS or f.count)
      t.row = t.row + (f.kind == "Localised" and LANGUAGE_COLUMNS * 4 or width * f.count)
      if f.id then t.id = f.offset end
    end
    at = math.ceil(at / 4) * 4
    if t.numbered then t.id, at = at, at + 4 end
    for _, f in ipairs(fields) do if f.name == facts.ids[name] then t.id = f.offset end end
    if not t.id then fail("%s: nothing numbers its rows", name) end
    t.size = at
    local client = record(name)
    if client then
      if client.size ~= t.size then fail("%s: a record of 0x%X bytes, the client's has 0x%X", name, t.size, client.size) end
      for _, f in ipairs(fields) do
        local member = client.at[f.offset]
        if member and not MEMBER[f.kind][member[2]] then
          fail("%s.%s: a %s, and the client's %s is of the type %s", name, f.name, f.kind, member[1], member[2])
        end
      end
      t.held = true
    end
    tables[#tables + 1] = t
  end
end
for what, list in pairs({ absent = absent, packed = packed, numbered = numbered, late = late }) do
  for name, seen in pairs(list) do if seen == true then fail("tables.lua: %s names %s, which has no store", what, name) end end
end
table.sort(tables, function(a, b) return a.name:lower() < b.name:lower() end)

-- ---- the files ------------------------------------------------------------------------------------------------------------

local function writer()
  local out = {}
  return out, function(s, ...) out[#out + 1] = select("#", ...) > 0 and s:format(...) or s end
end

local function head(w, what)
  w("// SPDX-License-Identifier: GPL-3.0-or-later")
  w("// Generated by tools/dbc of the SDK: do not edit.")
  for _, line in ipairs(what) do w(line == "" and "//" or "// " .. line) end
  w("")
end

--- The tables whose columns tables.lua changes.
local function changed()
  local list = {}
  for name in pairs(facts.columns) do list[#list + 1] = name end
  table.sort(list)
  return table.concat(list, ", ")
end

local catalog, w = writer()
head(w, {
  "The tables of the 3.3.5a client (build 12340) and the columns of their files.",
  "",
  "The names come from the definitions of WoWDBDefs (https://github.com/wowdev/WoWDBDefs), commit " .. facts.commit:sub(1, 12) .. ", under the",
  "Creative Commons Attribution-ShareAlike 4.0 licence (https://creativecommons.org/licenses/by-sa/4.0/). They were changed:",
  "columns named, renamed, joined or given another type in " .. changed() .. ", and tables left out.",
})
w('#include "runtime/dbc/Catalog.hpp"')
w("")
w("namespace wxl::runtime::dbc")
w("{")
w("    namespace")
w("    {")
w("        using enum Kind;")
w("")
w("        // The name, the first column, how many elements, the kind.")
w("        constexpr Field kAll[] = {")
local first = 0
for _, t in ipairs(tables) do
  t.first = first
  first = first + #t.fields
  w("            // %s", t.name)
  for _, f in ipairs(t.fields) do w('            { "%s", %d, %d, %s },', f.name, f.column, f.count, f.kind) end
end
w("        };")
w("    }")
w("")
w("    // The name, its fields, the columns and the bytes of a row in the file, whether a column numbers the rows.")
w("    const Table kTables[] = {")
for _, t in ipairs(tables) do
  w('        { "%s", kAll + %d, %d, %d, %d, %s },', t.name, t.first, #t.fields, t.columns, t.row, t.numbered and "false" or "true")
end
w("    };")
w("    static_assert(sizeof(kTables) / sizeof(kTables[0]) == kTableCount);")
w("}")

local stores, s = writer()
head(s, {
  "Where the 32-bit client holds each table of the catalogue, and where the members of a record are: one for each column in",
  "the order of the file, a localised text being one pointer.",
})
s('#include "engine/dbc/ClientRows.hpp"')
s("")
s("#include <wxl/offsets/free/G.hpp>")
s("")
s("namespace wxl::dbc")
s("{")
s("    namespace")
s("    {")
s("        namespace off = wxl::offsets;")
s("")
s("        // The offset of the first element of each field, in the order of the catalogue.")
s("        constexpr uint16_t kAll[] = {")
for _, t in ipairs(tables) do
  s("            // %s", t.name)
  local line = {}
  for n, f in ipairs(t.fields) do
    line[#line + 1] = ("0x%X,"):format(f.offset)
    if #line == 16 or n == #t.fields then s("            " .. table.concat(line, " ")); line = {} end
  end
end
s("        };")
s("    }")
s("")
s("    // The store, the bytes of a record, the member that holds the number of the row, whether the store is one of")
s("    // WowClientDB_RLE, whether it is read after the others, the offsets.")
s("    const Layout kLayouts[] = {")
for _, t in ipairs(tables) do
  s("        { off::%s, 0x%X, 0x%X, %s, %s, kAll + %d }, // %s", t.store, t.size, t.id, t.packed and "true" or "false",
    t.late and "true" or "false", t.first, t.name)
end
s("    };")
s("    static_assert(sizeof(kLayouts) / sizeof(kLayouts[0]) == runtime::dbc::kTableCount);")
s("}")

local stale, held = 0, 0
for _, t in ipairs(tables) do held = held + (t.held and 1 or 0) end
for path, lines in pairs({ ["src/runtime/dbc/Catalog.gen.cpp"] = catalog, ["src/engine/dbc/Stores.gen.cpp"] = stores }) do
  local text = table.concat(lines, "\n") .. "\n"
  path = opts.core .. "/" .. path
  if opts.check then
    if read(path) ~= text then io.stderr:write("dbc --check: ", path, " is not what the definitions give\n"); stale = stale + 1 end
  else
    local f = io.open(path, "wb") or fail("cannot write %s", path)
    f:write(text)
    f:close()
  end
end
print(("dbc: %d tables, %d fields, %d records held against the offsets%s"):format(#tables, first, held, opts.check and ", checked" or ""))
os.exit(stale == 0 and 0 or 1)
