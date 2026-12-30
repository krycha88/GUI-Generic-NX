-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

local n = 0
local meteo = "https://api.open-meteo.com/v1/forecast?latitude=50.06&longitude=19.94&current=temperature_2m"
local eco = "https://ecoharmonogram.pl/api/api.php"

local function pobierz(url, wynik)
  local ok = nx.http(url, nil, function(kod, _, blad)
    wynik(kod, blad)
  end)
  if not ok then
    wynik("X", "Nie zlecono zapytania")
  end
end

local function test()
  n = n + 1
  nx.log("Próba " .. n .. " - Open-Meteo")

  pobierz(meteo, function(a, bladM)
    nx.log("Meteo " .. a .. " " .. (bladM or ""))

    nx.after("eco", 5000, function()
      pobierz(eco, function(b, bladE)
        local opis = "#" .. n .. " M=" .. a .. " E=" .. b
        if bladE then
          nx.log(opis .. "\nE " .. bladE)
        elseif bladM then
          nx.log(opis .. "\nM " .. bladM)
        else
          nx.log(opis)
        end

        if bladM and bladE then
          nx.after("wynik", 30000, function()
            nx.log(opis .. "\nM " .. bladM)
          end)
        end
        nx.after("test", 60000, test)
      end)
    end)
  end)
end

nx.on_start(function()
  nx.log("Czekam 30 s")
  nx.after("test", 30000, test)
end)
