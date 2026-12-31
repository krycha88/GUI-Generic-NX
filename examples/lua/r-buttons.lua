-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Podmień numery kanałów i tokeny na wartości z zakładki Kanały.
nx.bind("btn1", 1, 1, false)
nx.bind("btn2", 2, 1, false)

local ostatnie = "Brak zdarzeń"

local function stan(alias)
  local wcisniety = nx.get(alias, "pressed")
  if wcisniety == nil then return "?" end
  return wcisniety and "wciśnięty" or "zwolniony"
end

local function pokaz()
  nx.log("1 " .. stan("btn1") .. ", 2 " .. stan("btn2") .. "\n" .. ostatnie)
end

local function obserwuj(alias)
  local function zapisz(zdarzenie)
    ostatnie = alias .. " " .. zdarzenie
    pokaz()
  end
  nx.on(alias, "change", pokaz)
  nx.on(alias, "click", function() zapisz("klik") end)
  nx.on(alias, "double_click", function() zapisz("dwuklik") end)
  nx.on(alias, "hold", function() zapisz("przytrzymanie") end)
end

obserwuj("btn1")
obserwuj("btn2")
nx.on_start(pokaz)
