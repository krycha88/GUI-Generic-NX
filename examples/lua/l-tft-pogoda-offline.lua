-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Przykładowe dane z Krakowa i prognoza na cztery dni bez połączenia z internetem.
nx.tft_page(2, "Pogoda")
nx.tft_weather(2, {
  city = "Kraków", temperature = 24, humidity = 54, wind = 12, icon = "partly",
  forecast = {
    {day = "Wt", temperature = 25, icon = "sun"},
    {day = "Śr", temperature = 21, icon = "rain"},
    {day = "Cz", temperature = 19, icon = "cloud"},
    {day = "Pt", temperature = 23, icon = "partly"}
  }
})
