-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- LIMONKA / Snake dla GUI-Generic-NX. Włącz dotyk i gesty na TFT.
-- Steruj gestem lub przyciskami. Przytrzymaj PAUZĘ, aby zacząć od nowa.
local PAGE = 1
local PION = false
local W, H = 11, 11
local N = W * H

local dark = "#071820"
local lime = "#D2FF59"
local ice = "#9EE9FF"
local gold = "#FFD053"
local coral = "#FF5869"
local grass = {{bg="#102D36"}, {bg="#153640"}}
local face = {bg=lime}
local body = {bg="#42DB96"}
local tip = {bg="#1F9D89"}
local apple = {bg=coral}
local bonus = {bg=gold}
local crash = {bg="#FFFFFF"}

local rows, columns = {}, {}
for x=1,W do columns[x]={width=1} end
for y=1,H do rows[y]={} end
local board = {rows=rows}
local direction = {left=-1, right=1, up=-W, down=W}
local mode, best = "ready", 0
local head, tail, length, food, points, level, prize
local heading, turn, second
local link = {}

-- Pola mają numery od 1 do N. Każdy segment wskazuje następny w stronę głowy.
local function paint(p, cell)
  local x = (p-1)%W+1
  local y = (p-1)//W+1
  rows[y][x] = cell or grass[1+(x+y)%2]
end

local function reset()
  for i=1,N do
    link[i] = nil
    paint(i)
  end
  length, points, level, prize = 4, 0, 1, 10
  heading, turn, second = 1, nil, nil
  head = (N+1)//2
  tail = head-length+1
  for i=tail,head-1 do
    link[i] = i+1
    paint(i,body)
  end
  link[head] = true
  food = head+3
  paint(tail,tip)
  paint(head,face)
  paint(food,apple)
end

local function placeFood()
  -- Losowanie spośród wolnych pól działa także przy ostatnim wolnym miejscu.
  local pick = math.random(N-length)
  for i=1,N do
    if not link[i] then
      pick = pick-1
      if pick == 0 then
        food = i
        prize = (length-4)%5 == 4 and 30 or 10
        paint(food,prize == 30 and bonus or apple)
        return
      end
    end
  end
end

local function stats()
  return {
    {text="Wynik  "..points, color=lime},
    {text="Rekord  "..best, color=ice},
    {text="Tempo  "..level, color=gold}
  }
end

local function key(id, label, at)
  return {id=id, type="text", at=at, bg="#143D52", border="#357592",
          items={{text=label, color=ice}}}
end

reset()
nx.tft_page(PAGE, {
  title="LIMONKA / SNAKE", title_color=lime, grid=16, background_color=dark,
  blocks={
    {id="board", type="table", at=PION and {1,1,16,11} or {1,1,10,16},
     columns=columns, rows=rows, bg=dark, border="#2D847A"},
    {id="score", type="text", at=PION and {1,12,7,3} or {11,1,6,4},
     items=stats(), bg=dark, border="#21505F"},
    {id="play", type="text", at=PION and {1,15,7,2} or {11,5,6,3},
     items={{text="START",color=dark}}, bg=lime, border=lime},
    key("up",    "GÓRA",  PION and {11,12,3,2} or {11,8,6,3}),
    key("left",  "LEWO",  PION and {8,12,3,5}  or {11,11,3,3}),
    key("right", "PRAWO", PION and {14,12,3,5} or {14,11,3,3}),
    key("down",  "DÓŁ",   PION and {11,14,3,3} or {11,14,6,3})
  }
})
nx.tft_show(PAGE)

local function panel()
  local title, label, color = "LIMONKA / SNAKE", "PAUZA", ice
  if mode == "pause" then
    title, label, color = "PAUZA", "WZNÓW", gold
  elseif mode == "lost" then
    title, label, color = "KONIEC / "..points.." PKT", "NOWA GRA", coral
  elseif mode == "won" then
    title, label, color = "WYGRANA / "..points.." PKT", "NOWA GRA", lime
  elseif prize == 30 then
    title, color = "ZŁOTY OWOC +30", gold
  end
  nx.tft_title(PAGE,title,color)
  nx.tft_set(PAGE,"play",{items={{text=label,color=dark}},bg=color,border=color})
  nx.tft_set(PAGE,"score",{items=stats()})
end

local step
local function schedule()
  local ms = math.max(180,460-(level-1)*35)
  if not nx.after("snake",ms,step) then
    mode = "pause"
    panel()
    nx.log("Snake: brak wolnego timera")
  end
end

step = function()
  if mode ~= "run" then return end
  heading, turn, second = turn or heading, second, nil
  local p = head+heading
  local wall = p<1 or p>N or (heading==1 and head%W==0)
               or (heading==-1 and head%W==1)
  if wall or (link[p] and p~=tail) then
    mode = "lost"
    paint(head,crash)
    nx.tft_set(PAGE,"board",board)
    panel()
    return
  end

  local eat = p==food
  if not eat then
    -- Wolno wejść na ogon, który w tym samym kroku opuszcza pole.
    local old = tail
    tail = link[old]
    link[old] = nil
    paint(old)
    paint(tail,tip)
  end
  link[head] = p
  paint(head,body)
  head = p
  link[head] = true
  paint(head,face)

  if eat then
    length = length+1
    points = points+prize
    best = math.max(best,points)
    level = math.min(9,1+(length-4)//4)
    if length==N then mode="won" else placeFood() end
    panel()
  end
  nx.tft_set(PAGE,"board",board)
  if mode=="run" then schedule() end
end

local function play(restart)
  nx.cancel("snake")
  if mode=="run" and not restart then
    mode = "pause"
  else
    if restart or mode~="pause" then
      reset()
      math.randomseed(nx.tick_ms(),best+1)
      nx.tft_set(PAGE,"board",board)
    end
    mode = "run"
    schedule()
  end
  panel()
end

local function steer(dir)
  local d = direction[dir]
  if not d or mode~="run" or second then return end
  local last = turn or heading
  if d==last or d==-last then return end
  if turn then second=d else turn=d end
end

nx.on_tap(PAGE,function(_,id,_,hold)
  if id=="play" then
    play(hold)
  elseif not hold then
    steer(id)
  end
end)
nx.on_swipe(PAGE,function(_,dir) steer(dir) end)
