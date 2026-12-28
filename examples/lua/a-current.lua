-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

nx.bind("gniazdo", 1, 1)
nx.bind("licznik", 2, 1)

local function ocena()
  local a = nx.get("licznik", "current", 1)
  if a == nil then return "fault", "Brak pomiaru prądu L1" end
  if a > 10 then return "trip", "Prąd L1 powyżej 10 A" end
  return "allow"
end

nx.protect("gniazdo", {"licznik"}, ocena)

-- Powiadomienie jest widoczne w symulacji.
nx.on_start(function()
  local decyzja, powod = ocena()
  if decyzja ~= "allow" then nx.notify("Gniazdo, faza L1", powod) end
end)
