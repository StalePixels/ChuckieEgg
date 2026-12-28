-- The probe of play.py. It holds keys, sets variables, and logs the state each frame.
--   CHUCKIE_MAP   the link map    CHUCKIE_OUT   the file to write
--   CHUCKIE_SNAPS the times of the snapshots    CHUCKIE_60 1: a picture of 60 Hz
--   CHUCKIE_PLAN  "SECONDS keys KEYS", "SECONDS set NAME OFFSET VALUE", one a line. The keys are held
--                 until the next line. "all N", "eggs N" and "lives N" are for the game that starts next. The seconds count from the first page of the program.
-- A line of the log: seconds, microseconds from the start of the frame until the program has the
-- next picture ready, seconds since the last one, x, y, air, eggs, level, lives, the time and the score.
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, ports = cpu.spaces["program"], cpu.spaces["io"]
local at = {}
for l in io.lines(os.getenv("CHUCKIE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local out = assert(io.open(os.getenv("CHUCKIE_OUT"), "w"))
local where, rows = {}, { [0] = "^ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "$LKJH", " #MNB" }
for r = 0, 7 do for b = 1, 5 do where[rows[r]:sub(b, b)] = { r, 1 << (b - 1) } end end
local plan, held = {}, {}
for l in os.getenv("CHUCKIE_PLAN"):gmatch("[^\n]+") do
    local t, what, rest = l:match("^([%d.]+) (%a+) ?(.*)$")
    plan[#plan + 1] = { tonumber(t), what, rest }
end
local begin
local snaps, first = {}, {}
for t in (os.getenv("CHUCKIE_SNAPS") or ""):gmatch("[%d.]+") do snaps[#snaps + 1] = tonumber(t) end
local function now() return m.time:as_double() end
KEYS = ports:install_read_tap(0, 0xFFFF, "keys", function(a, v)
    if a & 255 ~= 0xFE or not begin then return v end
    local down = 0
    for r = 0, 7 do if a & (0x100 << r) == 0 then down = down | (held[r] or 0) end end
    return v & ~down
end)
local last, frame = 0, 0
READY = mem:install_write_tap(at.ready, at.ready, "ready", function(_, v)
    if v ~= 1 or cpu.state["PC"].value < 0x8000 then return end
    if not begin then begin = now() end
    local t, g = now() - begin, at.g
    local b = function(o) return mem:read_u8(g + o) end
    local s = {}
    for i = 0, 5 do s[#s + 1] = b(56 + i) end
    out:write(string.format("%.4f %d %.4f %d %d %d %d %d %d %d%d%d %s %d\n", t, math.floor((now() - frame) * 1e6), t - last,
        b(0), b(1), b(5), b(62), b(63), b(64), b(15), b(16), b(17), table.concat(s), mem:read_u32(at.spent)))
    last = t
end)
FRAME = emu.add_machine_frame_notifier(function()
    frame = now()
    if not begin then return end
    local t = now() - begin
    if snaps[1] and snaps[1] <= t then
        m.screens[":screen"]:snapshot(string.format("at-%05.2f.png", table.remove(snaps, 1)))
    end
    while plan[1] and plan[1][1] <= t do
        local e = table.remove(plan, 1)
        if e[2] == "keys" then
            held = {}
            for c in e[3]:gmatch(".") do
                local w = where[c]
                held[w[1]] = (held[w[1]] or 0) | w[2]
            end
        elseif e[2] == "set" then
            local n, o, v = e[3]:match("([%w_]+) (%d+) (%d+)")
            mem:write_u8(at[n] + tonumber(o), tonumber(v))
        elseif e[2] == "all" or e[2] == "eggs" or e[2] == "lives" then
            first[e[2]] = tonumber(e[3])
        elseif e[2] == "end" then
            out:close() m:exit()
        end
    end
end)
-- the first time that a player gets his state: the game's own start has set it just before
LIVES = mem:install_write_tap(at.g + 64, at.g + 64, "lives", function(_, v)
    if v ~= 5 or not next(first) then return end
    if first.all then
        mem:write_u8(at.g + 63, first.all)
        local o = 0xB3B0 + 672 * (first.all & 7) - 0x8214
        for i = 0, 671 do mem:write_u8(at.maps + i, mem:read_u8(o + i)) end
    end
    if first.eggs then mem:write_u8(at.g + 62, first.eggs) end
    local n = first.lives
    first = {}
    return n
end)
-- the levels for the DAC, one in every four bytes of the copper's list: time, then the levels of a frame
local levels = os.getenv("CHUCKIE_LEVELS")
if levels then
    levels = assert(io.open(levels, "w"))
    local n, row, reg = 0, {}, 0
    LEVELS = ports:install_write_tap(0, 0xFFFF, "levels", function(a, v)
        if a == 0x243B then
            reg = v
        elseif a == 0x253B and reg == 0x60 then
            n = n + 1
            if n % 4 == 0 then row[#row + 1] = string.format("%02x", v) end
        end
    end)
    EACH = emu.add_machine_frame_notifier(function()
        if begin and #row > 0 then levels:write(string.format("%.4f ", now() - begin), table.concat(row), "\n") levels:flush() end
        n, row = 0, {}
    end)
end
if os.getenv("CHUCKIE_60") == "1" then          -- NextReg 5 bit 2
    local n = 0
    SIXTY = emu.add_machine_frame_notifier(function()
        n = n + 1
        if n == 370 then
            ports:write_u8(0x243b, 5)
            ports:write_u8(0x253b, ports:read_u8(0x253b) | 4)
        end
    end)
end
