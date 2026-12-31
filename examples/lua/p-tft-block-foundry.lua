-- BLOCK FOUNDRY v1.2 by Zibi_007 forum.supla.org | wersja zoptymalizowana
-- GUI-Generic-NX, ESP32-C6, SUPLA_LUA + SUPLA_TFT_ILI9341, dotyk i gesty.
-- Dotyk: przyciski L/P, OBROT, DOL, ZRZUC. Gesty na planszy:
-- lewo/prawo = przesun; gora = obroc; dol = zrzuc.
-- NOWA GRA / PAUZA / WZNOW; przytrzymaj KONIEC, aby zakonczyc i zapisac rekord.
local PAGE = 1
local START_MS = 850
local MIN_MS = 220
local ROWS_PER_LEVEL = 5
local SHOW_GHOST = true

local W,H = 8,13  -- 104 komorki, limit tabeli w firmware = 112
local KEY = "block_foundry_best_v1"
-- Symbole znakow sa wbudowane w fonty TFT (12..28 px).
local LEFT,RIGHT,ROTATE = "\u{25C0}\nLEWO", "\u{25B6}\nPRAWO", "\u{21BB}\nOBRÓT"
local DOWN,DROP = "\u{25BC} W DÓŁ", "\u{25BC}\u{25BC} ZRZUĆ"
local NEW_GAME,PAUSE,RESUME = "\u{25B6} NOWA GRA", "II PAUZA", "\u{25B6} WZNÓW"
-- Tlo, kolor napisu i ramki. Dla nieaktywnych przyciskow osobny neutralny styl.
local STYLE = {
  move   = {fg="#B5DBFF",bg="#174E93",border="#60A5FA"},
  rotate = {fg="#EDDFFF",bg="#6541A5",border="#C4A0FF"},
  down   = {fg="#B6FFF3",bg="#126C65",border="#45CDC1"},
  drop   = {fg="#FFE5AA",bg="#A05B16",border="#FBBF54"},
  start  = {fg="#C5FFE0",bg="#14644A",border="#35C98A"},
  stop   = {fg="#FFDBE0",bg="#65373F",border="#C26B78"},
  pause  = {fg="#EDF4FF",bg="#354358",border="#6B7E9A"},
  dim    = {fg="#8297A5",bg="#25323C",border="#405361"}
}
local C = {
  bg="#101B23", empty="#172933", empty2="#1A2E38", border="#526879",
  panel="#1B303C", text="#EDF6FA", blue="#86C8FF", amber="#FFD48A",
  green="#8EE5A7", red="#FFABB1"
}
-- Wlasne elementy z 2, 3 i 5 komorek; kazdy miesci sie w 3x3.
-- Kolory: wypelnienie, jasniejsza wersja aktywna i podglad ladowania.
local SHAPES = {
  {pattern={"##"},            color="#2B9EA1", bright="#5DDED8", ghost="#23494C"},
  {pattern={"##","#."},       color="#CB8663", bright="#FFBC8E", ghost="#573D35"},
  {pattern={"###"},           color="#8F77C0", bright="#C3AAFF", ghost="#413B58"},
  {pattern={".#.","###",".#."},color="#B7A443", bright="#E8D973", ghost="#49482E"},
  {pattern={"##","#.","##"},   color="#5286BA", bright="#8EBEF2", ghost="#2E4259"},
  {pattern={"###","#.#"},     color="#76A16A", bright="#ACDB9A", ghost="#354C39"},
  {pattern={"#..","##.",".##"},color="#AD6587", bright="#F0A0C2", ghost="#503747"},
}
assert(PAGE>=1 and PAGE<=12 and PAGE==math.floor(PAGE),"BLOCK FOUNDRY: PAGE 1..12")
assert(MIN_MS>=150 and START_MS>=MIN_MS and START_MS<=3000,"BLOCK FOUNDRY: zle czasy")
assert(ROWS_PER_LEVEL>=1 and ROWS_PER_LEVEL==math.floor(ROWS_PER_LEVEL),"BLOCK FOUNDRY: zly poziom")
local function int(n,lo,hi) return type(n)=="number" and n==math.floor(n) and n>=lo and n<=hi end
local function shape_from_pattern(pattern)
  local cells={}
  for y,line in ipairs(pattern) do
    for x=1,#line do if line:sub(x,x)=="#" then cells[#cells+1]={x-1,y-1} end end
  end
  return cells
end
local function bounds(cells)
  local w,h=0,0
  for _,p in ipairs(cells) do w=math.max(w,p[1]+1);h=math.max(h,p[2]+1) end
  return w,h
end
local function turned(cells)
  local _,h=bounds(cells);local result={}
  for i,p in ipairs(cells) do result[i]={h-1-p[2],p[1]} end
  return result
end
for _,s in ipairs(SHAPES) do
  s.rot={shape_from_pattern(s.pattern)}
  s.pattern=nil
  for i=2,4 do s.rot[i]=turned(s.rot[i-1]) end
end
local board,bag={},{}
local active,next_kind=nil,1
local score,lines,level,chain,best=0,0,1,0,0
local mode="ready" -- ready / run / pause / done
local reason="Dotknij NOWA GRA"
local persistent=false
local timer,generation=nil,0
local armed_at,armed_delay,remaining=nil,0,nil
local version,shown=-1,-2
local ready=false
local cache={}
local draw,finish,step,schedule

local function empty_row()
  local row={}
  for x=1,W do row[x]=0 end
  return row
end
local function clear_board()
  board={}
  for y=1,H do board[y]=empty_row() end
end
local function record_load()
  if not nx.storage then return end
  local ok,value=pcall(nx.storage.get,KEY,0)
  if ok then
    if int(value,0,1000000000) then best=value end
    persistent=true
  end
end
local function record_save()
  if not nx.storage then persistent=false;return end
  local ok,saved=pcall(nx.storage.set,KEY,best)
  persistent=ok and saved==true
end
local function refill()
  bag={}
  for i=1,#SHAPES do bag[i]=i end
  for i=#bag,2,-1 do local j=math.random(i);bag[i],bag[j]=bag[j],bag[i] end
end
local function take()
  if #bag==0 then refill() end
  local n=bag[#bag];bag[#bag]=nil;return n
end
local function cells(p) return SHAPES[p.kind].rot[p.rot] end
local function fits(p,x,y,rot)
  for _,q in ipairs(SHAPES[p.kind].rot[rot]) do
    local xx,yy=x+q[1],y+q[2]
    if xx<1 or xx>W or yy<1 or yy>H or board[yy][xx]~=0 then return false end
  end
  return true
end
local function landing()
  local y=active.y
  while fits(active,active.x,y+1,active.rot) do y=y+1 end
  return y
end
local function dirty() version=version+1 end
local function spawn()
  local s=SHAPES[next_kind]
  local w=bounds(s.rot[1])
  active={kind=next_kind,rot=1,x=(W-w)//2+1,y=1}
  next_kind=take()
  dirty()
  if not fits(active,active.x,active.y,active.rot) then
    active=nil;dirty();finish("Brak miejsca");return false
  end
  return true
end
local function cap(n) return math.min(1000000000,n) end
local function clear_full()
  local write,n=H,0
  for y=H,1,-1 do
    local full=true
    for x=1,W do if board[y][x]==0 then full=false;break end end
    if full then n=n+1 else board[write]=board[y];write=write-1 end
  end
  for y=write,1,-1 do board[y]=empty_row() end
  if n>0 then
    chain=chain+1
    score=cap(score+120*n*n*level+25*(chain-1)*level)
    lines=lines+n;level=1+lines//ROWS_PER_LEVEL
    reason=(chain>1 and "Seria x"..chain or "+"..n.." rząd")
  else chain=0;reason="Układaj klocki" end
end
local function lock()
  for _,q in ipairs(cells(active)) do board[active.y+q[2]][active.x+q[1]]=active.kind end
  active=nil
  clear_full()
  dirty()
  return spawn()
end
local function period()
  return math.max(MIN_MS,START_MS-(level-1)*65)
end
local function cancel()
  generation=generation+1
  if timer~=nil then nx.cancel(timer);timer=nil end
end
local function pause(reason_text)
  if mode~="run" then return end
  remaining=armed_at and math.max(50,armed_delay-nx.elapsed_ms(armed_at)) or period()
  cancel();armed_at=nil;mode="pause";reason=reason_text or "Pauza";draw()
end
schedule=function(ms)
  if mode~="run" then return end
  cancel()
  local token=generation
  armed_delay=math.max(50,math.floor(ms or period()));armed_at=nx.tick_ms()
  local id=nx.after(armed_delay,function()
    if token~=generation then return end
    timer=nil;step()
  end)
  if not id then
    pause("Błąd timera");return
  end
  timer=id
end
-- Gotowe opisy komorek, wspoldzielone przez plansze i podglad. Bez odczytow HTTP.
local function color_cell(bg) return {"",bg=bg,align="center"} end
local fixed,falling,shadow={},{},{}
for i,s in ipairs(SHAPES) do
  fixed[i]=color_cell(s.color);falling[i]=color_cell(s.bright);shadow[i]=color_cell(s.ghost)
  s.color,s.bright,s.ghost=nil,nil,nil
end
local empties={color_cell(C.empty),color_cell(C.empty2)}
local function blank(y,x) return empties[(x+y)%2+1] end
-- Bufory wielokrotnego uzytku: firmware kopiuje dane w tft_page/tft_set.
local rows,pnext={},{{},{},{}}
for y=1,H do rows[y]={} end
local board_update,next_update={rows=rows},{rows=pnext}
local function paint()
  for y=1,H do
    local src,dst=board[y],rows[y]
    for x=1,W do dst[x]=fixed[src[x]] or blank(y,x) end
  end
  if active and mode~="done" then
    local parts=cells(active)
    if SHOW_GHOST then
      local gy=landing()
      if gy>active.y then
        for _,q in ipairs(parts) do rows[gy+q[2]][active.x+q[1]]=shadow[active.kind] end
      end
    end
    for _,q in ipairs(parts) do rows[active.y+q[2]][active.x+q[1]]=falling[active.kind] end
  end
  return rows
end
local function preview()
  for y=1,3 do for x=1,3 do pnext[y][x]=blank(y,x) end end
  local s=SHAPES[next_kind];local w,h=bounds(s.rot[1])
  local ox,oy=(3-w)//2+1,(3-h)//2+1
  for _,q in ipairs(s.rot[1]) do pnext[oy+q[2]][ox+q[1]]=falling[next_kind] end
  return pnext
end
local function button(id,text,style)
  local prev=cache[id]
  if not prev or prev.text~=text or prev.style~=style then
    if nx.tft_set(PAGE,id,{items={{text=text,color=style.fg}},bg=style.bg,border=style.border}) then
      cache[id]={text=text,style=style}
    end
  end
end
draw=function()
  if not ready then return false end
  if shown~=version then
    paint()
    if nx.tft_set(PAGE,"board",board_update) then shown=version end
  end
  if cache.preview~=next_kind then
    preview()
    if nx.tft_set(PAGE,"next",next_update) then cache.preview=next_kind end
  end
  local st=cache.stats
  if not st or st.score~=score or st.lines~=lines or st.level~=level or st.best~=best
      or st.reason~=reason or st.persistent~=persistent or st.mode~=mode then
    local items={
      {text="Punkty: "..score,color=C.amber},
      {text="Rekord: "..best..(persistent and "" or " (RAM)"),color=C.blue},
      {text="Rzędy: "..lines.."  Poziom: "..level,color=C.text},
      {text=reason,color=mode=="done" and C.red or mode=="pause" and C.amber or C.green}
    }
    if nx.tft_set(PAGE,"stats",{items=items}) then
      cache.stats={score=score,lines=lines,level=level,best=best,reason=reason,persistent=persistent,mode=mode}
    end
  end
  local live=mode=="run"
  button("left",LEFT,live and STYLE.move or STYLE.dim)
  button("right",RIGHT,live and STYLE.move or STYLE.dim)
  button("rotate",ROTATE,live and STYLE.rotate or STYLE.dim)
  button("down",DOWN,live and STYLE.down or STYLE.dim)
  button("drop",DROP,live and STYLE.drop or STYLE.dim)
  local new_game=(mode=="ready" or mode=="done")
  button("start",new_game and NEW_GAME or "KONIEC (długo)",new_game and STYLE.start or STYLE.stop)
  button("pause",mode=="pause" and RESUME or PAUSE,
    mode=="pause" and STYLE.start or live and STYLE.pause or STYLE.dim)
  local title="BLOCK FOUNDRY"..(mode=="pause" and " - PAUZA" or mode=="done" and " - KONIEC" or "")
  if cache.title~=title and nx.tft_title(PAGE,title,C.blue) then cache.title=title end
  return shown==version
end
local function columns(n)
  local c={}
  for x=1,n do c[x]={width=1,align="center"} end
  return c
end
local function control(id,at,t,font)
  return {id=id,type="text",at=at,items={t},font=font or 16,fit=true,gap=0,pad=4,
    align="center",valign="center",bg="#263640",border=C.border,radius=6}
end
local function layout()
  local blocks={
    {id="board",type="table",at={1,1,4,12},font=12,pad=4,lines="all",valign="center",
      columns=columns(W),bg=C.empty,border=C.border,radius=4,rows=paint()},
    {id="stats",type="text",at={5,3,5,4},font=14,fit=true,pad=4,gap=0,align="left",valign="center",
      bg=C.panel,border=C.border,items={"Punkty: 0"}},
    {id="next",type="table",at={10,3,3,4},font=12,pad=4,lines="all",valign="center",
      title="Następny",title_font=12,columns=columns(3),bg=C.panel,border=C.border,rows=preview()},
    control("start",{5,1,4,2},NEW_GAME,16),
    control("pause",{9,1,4,2},PAUSE,16),
    control("left",{5,7,3,4},LEFT,28),
    control("rotate",{8,7,2,4},ROTATE,22),
    control("right",{10,7,3,4},RIGHT,28),
    control("down",{5,11,4,2},DOWN,16),
    control("drop",{9,11,4,2},DROP,16),
  }
  local ok=nx.tft_page(PAGE,{title="BLOCK FOUNDRY",title_color=C.blue,grid=12,background_color=C.bg,blocks=blocks})
  ready=ok==true;shown=-2;cache={}
  if not ready then return end
  draw();nx.tft_show(PAGE)
end
finish=function(text)
  if mode~="run" and mode~="pause" then return end
  cancel();armed_at=nil;remaining=nil;mode="done";reason=text or "Koniec gry";dirty()
  if score>best then best=score;record_save();reason="NOWY REKORD!" end
  draw()
end
local function advance(soft)
  if fits(active,active.x,active.y+1,active.rot) then
    active.y=active.y+1;dirty()
    if soft then score=cap(score+1) end
  else lock() end
end
step=function()
  if mode~="run" then return end
  -- Nie przesuwaj niewyswietlonego klocka, jesli kolejka TFT byla zajeta.
  if shown~=version then local ok=draw();schedule(ok and period() or 120);return end
  advance(false)
  if mode=="run" then local ok=draw();schedule(ok and period() or 120) end
end
local function start()
  cancel();clear_board();bag={};score,lines,level,chain=0,0,1,0
  remaining=nil;armed_at=nil;mode="run";reason="Układaj klocki";next_kind=take()
  if spawn() then local ok=draw();schedule(ok and period() or 120) end
end
local function resume()
  mode="run";reason="Układaj klocki";local ms=remaining or period();remaining=nil
  local ok=draw();schedule(ok and ms or 120)
end
local function move(dx)
  if fits(active,active.x+dx,active.y,active.rot) then active.x=active.x+dx;dirty();draw() end
end
-- Proste przesuniecia przy obrocie obok sciany; bez alokacji podczas ruchu.
local kicks={{0,0},{-1,0},{1,0},{-2,0},{2,0},{0,-1},{-1,-1},{1,-1}}
local function rotate()
  local r=active.rot%4+1
  for _,offset in ipairs(kicks) do
    local x,y=active.x+offset[1],active.y+offset[2]
    if fits(active,x,y,r) then active.x,active.y,active.rot=x,y,r;dirty();draw();return end
  end
end
local function drop()
  local y=landing();score=cap(score+2*(y-active.y));active.y=y;lock()
  if mode=="run" then local ok=draw();schedule(ok and period() or 120) end
end
local function play(action)
  if mode~="run" or not active then return end
  if shown~=version then draw();return end
  if action=="left" then move(-1)
  elseif action=="right" then move(1)
  elseif action=="rotate" then rotate()
  elseif action=="drop" then drop()
  elseif action=="down" then
    advance(true)
    if mode=="run" then local ok=draw();schedule(ok and period() or 120) end
  end
end

clear_board();record_load()
pcall(math.randomseed,nx.tick_ms(),nx.uptime_s())
layout()
nx.on_tap(PAGE,function(_,id,_,hold,col)
  if not ready then layout();if not ready then return end end
  if id=="start" then
    if hold and (mode=="run" or mode=="pause") then finish("Koniec gry")
    elseif not hold and (mode=="ready" or mode=="done") then start() end
    return
  elseif id=="pause" then
    if not hold then if mode=="run" then pause() elseif mode=="pause" then resume() end end
    return
  end
  if hold then return end
  if id=="board" and int(col,1,W) then
    if col<=W//2 then play("left") else play("right") end
  else play(id) end
end)
nx.on_swipe(PAGE,function(_,dir,id)
  if id~=nil and id~="board" then return end
  if dir=="up" then play("rotate")
  elseif dir=="down" then play("drop")
  elseif dir=="left" or dir=="right" then play(dir) end
end)
print("BLOCK FOUNDRY v1.2 by Zibi_007 forum.supla.org")
