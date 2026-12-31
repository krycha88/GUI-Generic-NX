-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Podmień numery kanałów i tokeny na wartości z zakładki Kanały.
nx.bind("heat1", 1, 1, false)
nx.bind("heat2", 2, 1, false)
nx.bind("pompa", 3, 1, true)

local function aktualizuj()
  local a = nx.get("heat1", "heating")
  local b = nx.get("heat2", "heating")
  if a or b then
    nx.action("pompa", "on")
  elseif a == false and b == false then
    nx.action("pompa", "off")
  end
end

nx.on_start(aktualizuj)
nx.on("heat1", "change", aktualizuj)
nx.on("heat2", "change", aktualizuj)
