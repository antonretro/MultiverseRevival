-- Mesen2 test-runner script: play a .spc file directly and log key-ons + envelopes (reference for spcrender validation)
local out = io.open("E:/mvr_music/tmp/val/spctrace.txt", "w")
local frames = tonumber(os.getenv("MVR_FRAMES") or "1800")
local n, dspaddr, c0 = 0, 0, nil
emu.addMemoryCallback(function(a, v) dspaddr = v end, emu.callbackType.write, 0xF2, 0xF2, emu.cpuType.spc, emu.memType.spcMemory)
emu.addMemoryCallback(function(a, v)
  if (dspaddr & 0x7F) == 0x4C and v ~= 0 then
    local c = emu.getState()["spc.cycle"]; c0 = c0 or c
    out:write(string.format("K %d %02X\n", c, v))
  end
end, emu.callbackType.write, 0xF3, 0xF3, emu.cpuType.spc, emu.memType.spcMemory)
emu.addEventCallback(function()
  n = n + 1
  local st = emu.getState()
  local e = {}
  for i = 0, 7 do e[#e + 1] = tostring(st["spc.dsp.voices[" .. i .. "].envVolume"]) end
  out:write(string.format("E %d %s\n", st["spc.cycle"], table.concat(e, " ")))
  if n >= frames then out:close(); emu.stop(0) end
end, emu.eventType.endFrame)
