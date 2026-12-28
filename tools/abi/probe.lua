-- SPDX-License-Identifier: GPL-3.0-or-later
-- The ABI as the compiler lays it out: a probe source over the headers, compiled with clang's record dump.

local M = {}

local function slurp(path)
  local f = io.open(path, "rb")
  if not f then return nil end
  local text = f:read("*a")
  f:close()
  return (text:gsub("\r\n", "\n"))
end

local function quote(s)
  if package.config:sub(1, 1) == "\\" then return '"' .. s .. '"' end
  return "'" .. s:gsub("'", "'\\''") .. "'"
end

-- What a number may look like once its parentheses are off: whole, hexadecimal, a bit (1u << 3), with a point or an exponent.
local NUMBERS = {
  "^%-?%d+[uUlL]*$", "^0[xX]%x+[uUlL]*$", "^%d+[uUlL]*%s*<<%s*%d+$",
  "^%-?%d+%.%d*[fF]?$", "^%-?%d+[eE][%+%-]?%d+[fF]?$", "^%-?%d+%.%d*[eE][%+%-]?%d+[fF]?$",
}

-- The number or the string literal that `text`, what follows the name of a #define, holds beside a comment; nil for none.
local function literal_of(text)
  local str, rest = text:match('^("[^"]*")%s*(.*)$')
  if str then return (rest == "" or rest:find("^/[/%*]")) and str or nil end
  local value = text:gsub("%s*//.*$", ""):gsub("%s*/%*.*$", "")
  value = value:match("^%((.*)%)$") or value
  for _, number in ipairs(NUMBERS) do
    if value:find(number) then return value end
  end
end

-- `#define NAME value` lines of a header whose value is a number or a string literal, with a comment behind it or not.
local function defines_of(text, out)
  for line in text:gmatch("[^\n]+") do
    local name, rest = line:match("^#define%s+([%w_]+)%s+(.-)%s*$")
    local value = name and literal_of(rest)
    if value then out[name] = value end
  end
end
M.defines_of = defines_of

-- The enumerators of `enum class Name : type { A = 0, ... }` with explicit values, as Name::A.
local function enums_of(text, out)
  for enum, body in text:gmatch("enum%s+class%s+([%w_]+)%s*:%s*[%w_]+%s*(%b{})") do
    for name, value in body:gmatch("([%w_]+)%s*=%s*(%-?%d+)") do out[enum .. "::" .. name] = value end
  end
end

-- The rows of an event table: WXL_EVENT(name, id, args).
local function events_of(text)
  local rows = {}
  for name, id, args in text:gmatch("WXL_EVENT%((%w+),%s*(%d+),%s*(%w+)%)") do
    rows[#rows + 1] = { id = tonumber(id), name = name, args = args }
  end
  return rows
end

local function probe_source(headers, structs, events)
  local lines = {}
  for _, h in ipairs(headers) do lines[#lines + 1] = string.format('#include "%s"', h) end
  if events then lines[#lines + 1] = '#include "wxl/Events.hpp"' end
  for _, s in ipairs(structs) do lines[#lines + 1] = string.format("static_assert(sizeof(%s) > 0);", s) end
  return table.concat(lines, "\n") .. "\n"
end

-- Each record the dump lays out: its field lines (offset | declaration) and its size line.
local function records_of(dump)
  local records, current = {}, nil
  for line in (dump .. "\n"):gmatch("([^\n]*)\n") do
    local offset, decl = line:match("^%s*([%d:%-]*) | (.*)$")
    if line:find("^%*%*%* Dumping AST Record Layout") then
      current = nil
    elseif decl and not current and offset ~= "" then
      local name = decl:match("^struct (.+)$") or decl:match("^class (.+)$") or decl:match("^union (.+)$")
      current = { fields = {} }
      if name then records[name] = current end
    elseif current and decl then
      -- "[sizeof=8, align=4" for the Microsoft ABI, "[sizeof=8, dsize=8, align=4" for the Itanium one.
      local size, align = decl:match("%[sizeof=(%d+)"), decl:match("[%[ ,]align=(%d+)")
      if size then current.size, current.align = tonumber(size), tonumber(align)
      elseif offset ~= "" then current.fields[#current.fields + 1] = offset .. " | " .. (decl:gsub("^  ", "")) end
    end
  end
  return records
end

-- The command line of the compiler over `source`, with the build's flags and include folders.
local function compile_line(opts, mode, source)
  local cmd = { quote(opts.compiler) }
  for _, flag in ipairs(opts.flags) do cmd[#cmd + 1] = quote(flag) end
  for _, dir in ipairs(opts.includes) do cmd[#cmd + 1] = quote("-I" .. dir) end
  cmd[#cmd + 1] = mode .. " " .. quote(source) .. " 2>&1"
  local line = table.concat(cmd, " ")
  -- cmd.exe drops the first and the last quote of a line that starts with one: an outer pair keeps the others.
  if package.config:sub(1, 1) == "\\" then line = '"' .. line .. '"' end
  return line
end

-- Drops the #define names the target does not define: a header may define a name for one architecture only, and
-- its text shows every branch.
local function keep_defined(opts, defines)
  local lines = {}
  for _, h in ipairs(opts.headers) do lines[#lines + 1] = string.format('#include "%s"', h) end
  local names = {}
  for name in pairs(defines) do
    if not name:find("::", 1, true) then names[#names + 1] = name end
  end
  table.sort(names)
  for _, name in ipairs(names) do
    lines[#lines + 1] = "#ifdef " .. name
    lines[#lines + 1] = '"wxl_abi_defined:' .. name .. '"' -- in a string: the name is not expanded
    lines[#lines + 1] = "#endif"
  end
  local source = opts.work .. "/abi_defines.cpp"
  local f = assert(io.open(source, "wb"))
  f:write(table.concat(lines, "\n") .. "\n")
  f:close()
  local pipe = assert(io.popen(compile_line(opts, "-E -P", source)))
  local text = pipe:read("*a")
  if not pipe:close() then error("abi_lock.lua: the defines probe does not preprocess:\n" .. text) end
  local defined = {}
  for name in text:gmatch('"wxl_abi_defined:([%w_]+)"') do defined[name] = true end
  for _, name in ipairs(names) do
    if not defined[name] then defines[name] = nil end
  end
end

-- { defines = {name = value} (enumerators too), events = {rows}, structs = {name = {size, align, fields}} }
function M.run(opts)
  local model = { defines = {}, events = {}, structs = {} }
  local names = {}
  for _, h in ipairs(opts.headers) do
    local text
    for _, dir in ipairs(opts.includes) do text = text or slurp(dir .. "/" .. h) end
    if not text then error("abi_lock.lua: " .. h .. " is not under any --include") end
    defines_of(text, model.defines)
    enums_of(text, model.defines)
    for name in text:gmatch("typedef%s+struct%s+([%w_]+)") do names[#names + 1] = name end
  end
  if opts.events then
    model.events = events_of(slurp(opts.events) or error("abi_lock.lua: no " .. opts.events))
    for _, row in ipairs(model.events) do names[#names + 1] = "wxl::events::" .. row.args end
  end

  local source = opts.work .. "/abi_probe.cpp"
  local f = assert(io.open(source, "wb"))
  f:write(probe_source(opts.headers, names, opts.events))
  f:close()
  keep_defined(opts, model.defines)
  local pipe = assert(io.popen(compile_line(opts, "-fsyntax-only -Xclang -fdump-record-layouts", source)))
  local dump = pipe:read("*a")
  local ok = pipe:close()
  if not ok then error("abi_lock.lua: the probe does not compile:\n" .. dump) end

  local records = records_of(dump)
  for _, name in ipairs(names) do
    model.structs[name] = records[name] or error("abi_lock.lua: the compiler laid out no " .. name)
  end
  return model
end

return M
