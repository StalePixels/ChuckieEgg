-- The probe of lockstep.py. It plays the keys of a scenario of rules.py on the Next, and logs the
-- state of the rules at the start of each step.
--   CHUCKIE_MAP, CHUCKIE_OUT, CHUCKIE_KEYS, CHUCKIE_LEVEL, CHUCKIE_EGGS, CHUCKIE_STEPS
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem, ports = cpu.spaces["program"], cpu.spaces["io"]
local at = {}
for l in io.lines(os.getenv("CHUCKIE_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local out = assert(io.open(os.getenv("CHUCKIE_OUT"), "w"))
local LEVEL, EGGS, STEPS = tonumber(os.getenv("CHUCKIE_LEVEL")), tonumber(os.getenv("CHUCKIE_EGGS")), tonumber(os.getenv("CHUCKIE_STEPS"))
local where, rows = {}, { [0] = "^ZXCV", "ASDFG", "QWERT", "12345", "09876", "POIUY", "$LKJH", " #MNB" }
for r = 0, 7 do for b = 1, 5 do where[rows[r]:sub(b, b)] = { r, 1 << (b - 1) } end end
local script, held = {}, {}
for l in io.lines(os.getenv("CHUCKIE_KEYS")) do
    local s, k = l:match("^(%d+) ?(.*)$")
    script[tonumber(s)] = k
end
local function hold(keys)
    held = {}
    for c in keys:gmatch(".") do
        local w = where[c]
        held[w[1]] = (held[w[1]] or 0) | w[2]
    end
end
KEYS = ports:install_read_tap(0, 0xFFFF, "keys", function(a, v)
    if a & 255 ~= 0xFE then return v end
    local down = 0
    for r = 0, 7 do if a & (0x100 << r) == 0 then down = down | (held[r] or 0) end end
    return v & ~down
end)
local function hex(a, n)
    local t = {}
    for i = a, a + n - 1 do t[#t + 1] = string.format("%02x", mem:read_u8(i)) end
    return table.concat(t)
end
local step, going = 0, false
STEP = mem:install_write_tap(at.steps, at.steps, "steps", function(_, v)
    if v == 0 or not going then return end
    step = step + 1
    if script[step] then hold(script[step]) end
    out:write(string.format("%d %d %s %s\n", step, math.floor(m.time:as_double() * 1e6), hex(at.g, 65), hex(at.maps, 672)))
    if step >= STEPS then out:close() m:exit() end
end)
-- the first page and the title: S and 1 are down. The first copy of a player gets the scenario's level
local frames = 0
FRAME = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == 560 and not going then hold("S1") end
end)
LIVES = mem:install_write_tap(at.g + 64, at.g + 64, "lives", function(_, v)
    if going or v ~= 5 then return end
    going = true
    mem:write_u8(at.g + 63, LEVEL)
    mem:write_u8(at.g + 62, EGGS)
    local o = 0xB3B0 + 672 * (LEVEL & 7) - 0x8214
    for i = 0, 671 do
        local b = mem:read_u8(o + i)
        for k = 0, 4 do mem:write_u8(at.maps + 672 * k + i, b) end
    end
    hold("")
    return 200
end)
