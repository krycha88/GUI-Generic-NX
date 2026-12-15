-- SPDX-FileCopyrightText: NOASSERTION
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Na urządzeniu skopiuj powiązanie kanału licznika ze strony Skrypty Lua.
-- Zachowaj alias "licznik". Poniższe wartości służą do symulacji.
nx.bind("licznik", 2, 1)

local prog = 10
local powiadomiono = false

local function sprawdz_prad()
  local prad = nx.get("licznik", "current", 1)
  if prad == nil then return end

  if prad <= prog then
    powiadomiono = false
  elseif not powiadomiono then
    powiadomiono = nx.notify("Gniazdko", "Prąd L1 przekroczył ustawiony próg.")
  end
end

nx.on("licznik", "change", sprawdz_prad)
nx.on_start(sprawdz_prad)
