-- BizHawk Lua probe for the LV2 SNES ROM: dumps full VRAM, CGRAM, OAM and
-- screenshots every DUMP_EVERY frames while pressing START/A to walk from the
-- title into the game, then exits.
local OUT = "C:/Users/dias/AppData/Local/Temp/lvnx-title/snes_out/"
local DUMP_EVERY = 300
local STOP_AT = 1800
local frame = 0

local function dump(name, domain, size)
    local f = io.open(OUT .. name, "wb")
    if not f then return end
    for i = 0, size - 1 do f:write(string.char(memory.read_u8(i, domain))) end
    f:close()
end

local log = io.open(OUT .. "bizhawk.log", "w")
local function L(s) log:write(s .. "\n"); log:flush() end
L("probe start")

while frame < STOP_AT do
    local st = (frame >= 300 and frame < 306) or (frame >= 900 and frame < 906)
    local a = (frame >= 400 and (frame % 45) < 3)
    joypad.set({ Start = st, A = a }, 1)
    emu.frameadvance()
    frame = frame + 1
    if frame % DUMP_EVERY == 0 then
        dump(string.format("cgram_%04d.bin", frame), "CGRAM", 512)
        dump(string.format("vram_%04d.bin", frame), "VRAM", 0x10000)
        dump(string.format("oam_%04d.bin", frame), "OAM", 544)
        client.screenshot(OUT .. string.format("shot_%04d.png", frame))
        L("f" .. frame .. " dumped")
    end
end
L("done")
log:close()
client.exit()
