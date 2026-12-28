-- Runs the original in a 48K Spectrum in MAME, from the bytes of the tape, and logs
-- its state at the start of each step of its main loop. rules.py starts it.
--   CHUCKIE_TAP   the tape        CHUCKIE_LOG  the file to write
--   CHUCKIE_KEYS  "STEP KEYS" lines: from that step on, these keys are down
--   CHUCKIE_LEVEL, CHUCKIE_EGGS   the first level, from 0, and its number of eggs
--   CHUCKIE_STEPS                 the steps to run
-- S is a step: its number, the time in T-states, the state, the map.
-- B is a sound: pitch and length. V is a word for the speech box.
local out = assert(io.open(os.getenv("CHUCKIE_LOG"), "w"))
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, ports = cpu.spaces["program"], cpu.spaces["io"]
local STEPS = tonumber(os.getenv("CHUCKIE_STEPS"))
local LEVEL = tonumber(os.getenv("CHUCKIE_LEVEL") or "0")
local EGGS = tonumber(os.getenv("CHUCKIE_EGGS") or "12")

local where, rows = {}, { [0] = "^ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "$LKJH", " #MNB" }
for r = 0, 7 do for b = 1, 5 do where[rows[r]:sub(b, b)] = { r, 1 << (b - 1) } end end
local held = {}
local function hold(keys)
    held = {}
    for c in keys:gmatch(".") do
        local w = where[c]
        held[w[1]] = (held[w[1]] or 0) | w[2]
    end
end
local script = {}
for l in io.lines(os.getenv("CHUCKIE_KEYS")) do
    local s, k = l:match("^(%d+) ?(.*)$")
    script[tonumber(s)] = k
end

local function hex(a, n)
    local t = {}
    for i = a, a + n - 1 do t[#t + 1] = string.format("%02x", mem:read_u8(i)) end
    return table.concat(t)
end
local function now() return math.floor(m.time:as_double() * 3500000 + .5) end

sound = 0
local step, stopped = 0, false
local function finish(why)
    if stopped then return end
    stopped = true
    out:write(why, "\n") out:close() m:exit()
end

local function start()
    local f = assert(io.open(os.getenv("CHUCKIE_TAP"), "rb"))
    f:seek("set", 1674)
    local code = f:read(18900)
    f:close()
    for i = 1, #code do mem:write_u8(0x8214 + i - 1, code:byte(i)) end
    mem:write_u16(0x5C3D, 1)
    local map = 0xB3B0 + 0x2A0 * (LEVEL & 7)
    mem:write_u8(0xA618, LEVEL)             -- the first level of each player
    mem:write_u8(0xA611, EGGS)
    mem:write_u8(0xA61F, 200)               -- lives
    mem:write_u16(0xA5FD, map)
    hold("S1")
    taps = {
        mem:install_write_tap(0x7373, 0x7373, "word", function(_, v)
            local pc = cpu.state["PC"].value
            if pc >= 0x9D02 and pc <= 0x9D05 then out:write(string.format("W %d %d\n", now(), cpu.state["DE"].value)) end
        end),
        mem:install_write_tap(0x72DC, 0x72DC, "step", function(_, v)
            if v ~= 0x82 then return end
            step = step + 1
            if script[step] then hold(script[step]) end
            out:write(string.format("S %d %d ", step, now()), hex(0x72D8, 5), " ", hex(0x7325, 6), " ",
                hex(0x733C, 1), hex(0x733F, 57), " ", hex(0x6EC8, 6), hex(0x6EE6, 1), hex(0x6EEB, 1), hex(0x6EF0, 1), " ", hex(0x61A8, 672), "\n")
            if step >= STEPS then finish("DONE") end
        end),
        ports:install_read_tap(0, 0xFFFF, "keys", function(a, v)
            if a & 1 == 1 then return v end
            local down = 0
            for r = 0, 7 do if a & (0x100 << r) == 0 then down = down | (held[r] or 0) end end
            return 0xBF & ~down
        end),
        ports:install_write_tap(0, 0xFFFF, "out", function(a, v)
            if a & 255 == 0x9F then
                out:write(string.format("V %d %d\n", now(), v))
            elseif a & 255 == 0xFE and v == 0x10 then
                local pc, hl = cpu.state["PC"].value, cpu.state["HL"].value
                if pc >= 0x9CA6 and pc <= 0x9CA8 then
                    if hl ~= sound - 1 then out:write(string.format("B %d %d %d\n", now(), hl >> 8, hl & 255)) end
                    sound = hl
                end
            end
        end),
    }
    cpu.state["SP"].value = 0x5FFE
    cpu.state["PC"].value = 0xA410
end

local frames = 0
emu.register_frame_done(function()
    frames = frames + 1
    if frames == 100 then
        local ok, e = pcall(start)
        if not ok then finish("ERROR " .. tostring(e)) end
    end
end)
