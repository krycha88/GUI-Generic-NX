-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

local miejscowosc, gmina = "Bogdaniec", "Zabłudów"
local ulica, numer = "Bogdaniec", "1"
local wariant, godzina = "jedn", 18
local api = "https://ecoharmonogram.pl/api/api.php"
local enc = nx.urlencode
local jutro, adres, okres, gotowe, grupy

local function pobierz(akcja, dane, odbierz)
  local post = "funcVersion=3&appVersion=107&systemId=1&clientId=nx&lng=pl&action="
  if not nx.http(api, post .. akcja .. dane, function(kod, tekst)
    if kod ~= 200 then return nx.log(akcja .. " HTTP " .. kod) end
    local j
    if akcja == "getSchedules" then
      j = nx.json_decode(tekst, "schedules", "month", jutro.month)
    else
      j = nx.json_decode(tekst)
    end
    if j then odbierz(j) else nx.log("Błąd JSON " .. akcja) end
  end) then nx.log("HTTPS niedostępne") end
end

local function przypomnij(j)
  if not j.schedules or not j.scheduleDescription or #j.scheduleDescription == 0 then
    return nx.log("Brak harmonogramu")
  end
  local nazwy, tekst = {}, ""
  for i = 1, #j.scheduleDescription do
    local a = j.scheduleDescription[i]
    nazwy[a.id] = a.name
  end
  for i = 1, #j.schedules do
    local a = j.schedules[i]
    local n = nazwy[a.scheduleDescriptionId]
    if n and not nx.contains(n, "PŁATNOŚCI") and a.year == "" .. jutro.year and
       nx.contains(";" .. a.days .. ";", ";" .. jutro.day .. ";") then
      if #tekst + #n < 245 then
        tekst = tekst .. (tekst == "" and "" or ", ") .. n
      else
        tekst = "Kilka frakcji, sprawdź harmonogram"
        break
      end
      nazwy[a.scheduleDescriptionId] = nil
    end
  end
  local t = nx.time(1)
  if not t or t.date ~= jutro.date then return end
  if tekst == "" then nx.log("Jutro brak odbioru")
  elseif not nx.notify("Wywóz odpadów", "Jutro: " .. tekst) then return end
  gotowe = t.date
end

local function ulice(j)
  local g = j.groups
  if g and g.groupId and g.groupId ~= "" and g.items then
    grupy = grupy + 1
    if grupy > 5 then return nx.log("Sprawdź wariant") end
    for i = 1, #g.items do
      local a = g.items[i]
      if nx.contains(a.name, wariant) then
        return pobierz("getStreets", adres .. enc(g.groupId) ..
          "&choosedStreetIds=" .. enc(a.choosedStreetIds), ulice)
      end
    end
    return nx.log("Sprawdź wariant")
  end
  local s = j.streets
  if not s or #s ~= 1 or s[1].name ~= ulica or not s[1].id or nx.contains(s[1].id, ",") then
    return nx.log("Sprawdź ulicę i numer")
  end
  pobierz("getSchedules", "&streetId=" .. s[1].id .. okres, przypomnij)
end

local function sprawdz()
  nx.after("odpady", 300000, sprawdz)
  local t = nx.time(1)
  if not t or t.hour < godzina or gotowe == t.date then return end
  jutro, grupy = t, 0
  pobierz("getTowns", "&townName=" .. enc(miejscowosc), function(j)
    local id
    for i = 1, #(j.towns or {}) do
      local a = j.towns[i]
      if a.name == miejscowosc and (gmina == "" or a.district == gmina) then
        if id then return nx.log("Podaj gminę") end
        id = "&townId=" .. a.id
      end
    end
    if not id then return nx.log("Sprawdź miejscowość") end
    pobierz("getSchedulePeriods", id, function(p)
      for i = 1, #(p.schedulePeriods or {}) do
        local a = p.schedulePeriods[i]
        if a.startDate <= jutro.date and jutro.date <= a.endDate then
          okres = "&schedulePeriodId=" .. a.id
          adres = id .. okres .. "&streetName=" .. enc(ulica) ..
            "&number=" .. enc(numer) .. "&groupId="
          return pobierz("getStreets", adres .. "1&choosedStreetIds=", ulice)
        end
      end
      nx.log("Brak okresu na jutro")
    end)
  end)
end

nx.on_start(sprawdz)
