-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

nx.bind("grzalka", 1, 1)
nx.bind("licznik", 2, 1)
nx.bind("sonda", 3, 1)
nx.bind("kontakt", 4, 1)

local function ocena()
  local w = nx.get("licznik", "power", 1)
  local t = nx.get("sonda", "temperature")
  local open = nx.get("kontakt", "open")
  if w == nil or t == nil or open == nil then
    return "fault", "Niepełne pomiary"
  end
  if t >= 70 or (w > 1800 and open) then
    return "trip", "Temperatura lub moc przy otwartym oknie"
  end
  if open then return "block", "Otwarte okno" end
  return "allow"
end

nx.protect("grzalka", {"licznik", "sonda", "kontakt"}, ocena)

-- Powiadomienie jest widoczne w symulacji.
nx.on_start(function()
  local decyzja, powod = ocena()
  if decyzja ~= "allow" then nx.notify("Ochrona grzałki", powod) end
end)
