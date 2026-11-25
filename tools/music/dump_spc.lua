-- Mesen2 test-runner script: dumps every AddmusicK song of an SMW hack to .spc files.
-- Config comes from E:/mvr_music/tmp/dumpcfg.txt (or MVR_DUMP_CFG lines): outdir, game, song list.
-- Usage: Mesen.exe --testrunner <rom> dump_spc.lua   (portable settings.json with AllowIoOsAccess=true)
local cfgPath = "E:/mvr_music/tmp/dumpcfg.txt"
local cfg = {}
for line in io.lines(cfgPath) do
  local k, v = line:match("^(%w+)=(.*)$")
  if k then cfg[k] = v end
end
local outdir = cfg.outdir
local game = cfg.game or ""
local bootFrames = tonumber(cfg.boot or "420")
local songs = {}
for tok in cfg.songs:gmatch("%x+") do table.insert(songs, tonumber(tok, 16)) end
local log = io.open(outdir .. "/dumplog.txt", "w")
log:write("start\n"); log:flush()
local WRAM, SPCRAM, DSPR = emu.memType.snesWorkRam, emu.memType.spcRam, emu.memType.spcDspRegisters
-- SA-1 Pack moves SMW's $7E0100-$7E1FFF into BW-RAM ($40:0100-$40:1FFF = save RAM offset)
local SOUNDRAM = WRAM
if cfg.sa1 == "1" then SOUNDRAM = emu.memType.snesSaveRam end

local function guard(fn)
  return function(...)
    local ok, err = pcall(fn, ...)
    if not ok then log:write("ERROR: " .. tostring(err) .. "\n"); log:flush(); emu.stop(2) end
  end
end

local traceStart, traceEnd, traceLog = 0, 0, nil
local frame, idx, phase, reqFrame = 0, 0, "boot", 0
local state = nil
local dspaddr = 0
local pendingKon = nil

local function pad(s, n) s = s or ""; if #s > n then s = s:sub(1, n) end; return s .. string.rep("\0", n - #s) end

local function dumpSpc(song, konValue)
  local st = emu.getState()
  local parts = {}
  local hdr = "SNES-SPC700 Sound File Data v0.30" .. string.char(26, 26, 26, 30)
  local pc = st["spc.pc"]
  hdr = hdr .. string.char(pc & 0xFF, (pc >> 8) & 0xFF, st["spc.a"], st["spc.x"], st["spc.y"], st["spc.ps"], st["spc.sp"], 0, 0)
  local title = string.format("Song %02X", song)
  local id = pad(title, 32) .. pad(game, 32) .. pad("mvr dump_spc.lua", 16) .. pad("AddmusicK song " .. string.format("%02X", song), 32)
          .. pad("", 11) .. pad("0", 3) .. pad("0", 5) .. pad("", 32) .. "\0" .. "\0"
  hdr = hdr .. id
  hdr = hdr .. string.rep("\0", 0x100 - #hdr)
  table.insert(parts, hdr)
  local ram = {}
  for i = 0, 0xFFFF do ram[i + 1] = emu.read(i, SPCRAM) end
  -- I/O registers as SPC players expect them
  local ctl = 0
  for t = 0, 2 do if st["spc.timer" .. t .. ".enabled"] then ctl = ctl | (1 << t) end end
  if st["spc.romEnabled"] then ctl = ctl | 0x80 end
  ram[0xF0 + 1] = 0x0A
  ram[0xF1 + 1] = ctl
  ram[0xF2 + 1] = st["spc.dspReg"]
  for p = 0, 3 do ram[0xF4 + p + 1] = st["spc.cpuRegs[" .. p .. "]"] end
  ram[0xF8 + 1] = st["spc.ramReg[0]"]; ram[0xF9 + 1] = st["spc.ramReg[1]"]
  for t = 0, 2 do
    ram[0xFA + t + 1] = st["spc.timer" .. t .. ".target"]
    ram[0xFD + t + 1] = st["spc.timer" .. t .. ".output"] & 0x0F
  end
  local chunk = {}
  for i = 1, 0x10000 do
    chunk[#chunk + 1] = string.char(ram[i])
    if #chunk == 4096 then table.insert(parts, table.concat(chunk)); chunk = {} end
  end
  local dsp = {}
  for i = 0, 127 do dsp[i + 1] = emu.read(i, DSPR) end
  if konValue then dsp[0x4C + 1] = konValue end
  ram[0xF3 + 1] = dsp[(st["spc.dspReg"] & 0x7F) + 1]
  local ds = {}
  for i = 1, 128 do ds[i] = string.char(dsp[i]) end
  table.insert(parts, table.concat(ds))
  table.insert(parts, string.rep("\0", 64))
  local ex = {}
  for i = 0xFFC0, 0xFFFF do ex[#ex + 1] = string.char(ram[i + 1]) end
  table.insert(parts, table.concat(ex))
  local f = io.open(string.format("%s/%02X.spc", outdir, song), "wb")
  f:write(table.concat(parts)); f:close()
  -- also log the bytes around PC to see which instruction did the KON write
  local around = {}
  for i = pc - 3, pc + 1 do around[#around + 1] = string.format("%02X", ram[(i & 0xFFFF) + 1]) end
  log:write(string.format("song %02X dumped frame %d (+%d) pc=%04X a=%02X x=%02X y=%02X psw=%02X sp=%02X kon=%02X bytes[pc-3..pc+1]=%s ports=%02X %02X %02X %02X\n",
    song, frame, frame - reqFrame, pc, st["spc.a"], st["spc.x"], st["spc.y"], st["spc.ps"], st["spc.sp"], konValue or 0, table.concat(around, " "),
    ram[0xF5], ram[0xF6], ram[0xF7], ram[0xF8]))
  log:flush()
end

emu.addMemoryCallback(guard(function(a, v) dspaddr = v end), emu.callbackType.write, 0xF2, 0xF2, emu.cpuType.spc, emu.memType.spcMemory)
emu.addMemoryCallback(guard(function(a, v)
  if phase == "armed" and (dspaddr & 0x7F) == 0x4C and v ~= 0 then
    dumpSpc(songs[idx], v)
    phase = "done"
    if cfg.trace then
      phase = "trace"; traceStart = emu.getState()["spc.cycle"]; traceEnd = frame + tonumber(cfg.trace)
      traceLog = io.open(outdir .. string.format("/trace_%02X.txt", songs[idx]), "w")
      traceLog:write(string.format("K 0 %d %02X\n", 0, v))
    end
  elseif phase == "trace" and (dspaddr & 0x7F) == 0x4C and v ~= 0 then
    local cyc = emu.getState()["spc.cycle"] - traceStart
    traceLog:write(string.format("K %d %d %02X\n", cyc, cyc // 32, v))
  end
end), emu.callbackType.write, 0xF3, 0xF3, emu.cpuType.spc, emu.memType.spcMemory)

local function muteSfx()
  emu.write(0x1DF9, 0, SOUNDRAM); emu.write(0x1DFA, 0, SOUNDRAM); emu.write(0x1DFC, 0, SOUNDRAM)
end

local function envSum(st)
  local e = 0
  for i = 0, 7 do e = e + st["spc.dsp.voices[" .. i .. "].envVolume"] end
  return e
end

-- savestate calls are only allowed inside a main-CPU exec callback: hook one temporarily
local pendingOp, execRef = nil, nil
local function runOnCpu(fn)
  pendingOp = fn
  execRef = emu.addMemoryCallback(guard(function()
    if pendingOp then local f = pendingOp; pendingOp = nil; f() end
  end), emu.callbackType.exec, 0x0000, 0xFFFFFF, emu.cpuType.snes, emu.memType.snesMemory)
end

local function startSong()
  idx = idx + 1
  if idx > #songs then log:write("all done\n"); log:close(); emu.stop(0); return end
  phase = "loading"
  runOnCpu(function()
    emu.loadSavestate(state)
    emu.write(0x1B000, 0, WRAM)  -- AMK's "current song" ($7FB000): clear so re-requesting the playing song restarts it
    emu.write(0x1DFB, songs[idx], SOUNDRAM)
    muteSfx()
    reqFrame = frame
    phase = "wait"
  end)
end

emu.addEventCallback(guard(function()
  frame = frame + 1
  if frame % 60 == 0 then log:write("hb ", frame, " ", phase, "\n"); log:flush() end
  if phase ~= "boot" then muteSfx() end
  if phase == "boot" then
    if frame >= bootFrames then
      muteSfx()
      phase = "saving"
      runOnCpu(function() state = emu.createSavestate(); phase = "saved" end)
    end
    return
  end
  if execRef and not pendingOp then emu.removeMemoryCallback(execRef, emu.callbackType.exec, 0x0000, 0xFFFFFF, emu.cpuType.snes, emu.memType.snesMemory); execRef = nil end
  if phase == "saved" then startSong(); return end
  if phase == "wait" then
    if frame - reqFrame >= 2 and envSum(emu.getState()) == 0 then phase = "armed" end
  end
  if phase == "trace" then
    local st = emu.getState()
    local cyc = st["spc.cycle"] - traceStart
    local e = {}
    for i = 0, 7 do e[#e + 1] = tostring(st["spc.dsp.voices[" .. i .. "].envVolume"]) end
    traceLog:write(string.format("E %d %d %s\n", cyc, cyc // 32, table.concat(e, " ")))
    if frame >= traceEnd then traceLog:close(); phase = "done" end
  end
  if phase == "done" then startSong(); return end
  if (phase == "wait" or phase == "armed") and frame - reqFrame > tonumber(cfg.timeout or "600") then
    log:write(string.format("song %02X FAILED phase=%s\n", songs[idx], phase)); log:flush()
    startSong()
  end
end), emu.eventType.endFrame)
