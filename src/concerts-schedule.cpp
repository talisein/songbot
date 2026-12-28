/*
    Songbot: Hatsune Miku Concert Database for Discord
    Copyright (C) 2025  Andrew Potter

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

/* When and where each show starts, and which variants of the setlist it played.
 * ADD SHOWS HERE.
 *
 * The strings after `nullopt` (the duration) are the variants, spelled as in
 * concerts-setlists.cpp: list every one that has a song this show played. The
 * tests check that each show gets one song at each position. */
module concerts;

import std;

using namespace std::literals;

namespace {
  named_zone JST;
  named_zone VANCOUVER_TZ;
  named_zone PST;
  named_zone PHOENIX_TZ;
  named_zone MST;
  named_zone DENVER_TZ;
  named_zone CST;
  named_zone EST;
  named_zone DETROIT_TZ;
  named_zone TORONTO_TZ;
  named_zone MEXICO_CITY_TZ;
  named_zone MONTERREY_TZ;
  named_zone AUCKLAND_TZ;
  named_zone BRISBANE_TZ;
  named_zone SYDNEY_TZ;
  named_zone MELBOURNE_TZ;
  named_zone PERTH_TZ;
  named_zone BANGKOK_TZ;
  named_zone HONGKONG_TZ;
  named_zone JAKARTA_TZ;
  named_zone MANILA_TZ;
  named_zone SINGAPORE_TZ;
  named_zone KUALALUMPUR_TZ;
  named_zone TAIPEI_TZ;
  named_zone SEOUL_TZ;
  named_zone SHANGHAI_TZ;
  named_zone CHICAGO_TZ;
  named_zone LONDON_TZ;
  named_zone BRUSSELS_TZ;
  named_zone AMSTERDAM_TZ;
  named_zone BERLIN_TZ;
  named_zone DUSSELDORF_TZ;
  named_zone PARIS_TZ;
  named_zone MADRID_TZ;
  named_zone LISBON_TZ;

  std::once_flag live_events_init_flag;
  std::vector<live_event> live_events_storage;

  named_zone locate(std::string_view name)
  {
    return { std::chrono::locate_zone(name), name };
  }

  /* For the rows of the table */
  live_event known_as(std::string_view name, live_event show)
  {
    show.known_as = name;
    return show;
  }

  live_event online(live_event show)
  {
    show.online = true;
    return show;
  }

  live_event time_unknown(live_event show)
  {
    show.time_known = false;
    return show;
  }

  void init_live_events()
  {
    try {
      JST            = locate("Asia/Tokyo");
      VANCOUVER_TZ   = locate("America/Vancouver");
      PST            = locate("America/Los_Angeles");
      PHOENIX_TZ     = locate("America/Phoenix");
      MST            = locate("America/Denver");
      DENVER_TZ      = locate("America/Denver");
      CST            = locate("America/Chicago");
      EST            = locate("America/New_York");
      DETROIT_TZ     = locate("America/Detroit");
      TORONTO_TZ     = locate("America/Toronto");
      MEXICO_CITY_TZ = locate("America/Mexico_City");
      MONTERREY_TZ   = locate("America/Monterrey");
      AUCKLAND_TZ    = locate("Pacific/Auckland");
      BRISBANE_TZ    = locate("Australia/Brisbane");
      SYDNEY_TZ      = locate("Australia/Sydney");
      MELBOURNE_TZ   = locate("Australia/Melbourne");
      PERTH_TZ       = locate("Australia/Perth");
      BANGKOK_TZ     = locate("Asia/Bangkok");
      HONGKONG_TZ    = locate("Asia/Hong_Kong");
      JAKARTA_TZ     = locate("Asia/Jakarta");
      MANILA_TZ      = locate("Asia/Manila");
      SINGAPORE_TZ   = locate("Asia/Singapore");
      KUALALUMPUR_TZ = locate("Asia/Kuala_Lumpur");
      TAIPEI_TZ      = locate("Asia/Taipei");
      SEOUL_TZ       = locate("Asia/Seoul");
      SHANGHAI_TZ    = locate("Asia/Shanghai");
      CHICAGO_TZ     = locate("America/Chicago");
      LONDON_TZ      = locate("Europe/London");
      BRUSSELS_TZ    = locate("Europe/Brussels");
      AMSTERDAM_TZ   = locate("Europe/Amsterdam");
      BERLIN_TZ      = locate("Europe/Berlin");
      DUSSELDORF_TZ  = locate("Europe/Berlin");
      PARIS_TZ       = locate("Europe/Paris");
      MADRID_TZ      = locate("Europe/Madrid");
      LISBON_TZ      = locate("Europe/Lisbon");
    } catch (std::runtime_error &e) {
      std::println(std::cerr, "Failed to load required timezones. This is likely due to an incompatibility between the latest tzdb 20204b and GCC 14s stdlib, see bug 116657.\nSpecific error: {}\nTerminating", e.what());
      std::exit(1);
    }
    using namespace std::literals;
    using std::chrono::local_days;
    using std::nullopt;
    live_events_storage = {
      { MIKUFES09, 2522, { JST, local_days{2009y/8/31} + 19h }, "Studio Coast", "Tokyo", "" },
      { SANKYUGD, 2520, { JST, local_days{2010y/3/9} + 13h + 30min }, "Zepp Tokyo", "Tokyo", "", nullopt, { "Day" } },
      { SANKYUGD, 2520, { JST, local_days{2010y/3/9} + 19h + 30min }, "Zepp Tokyo", "Tokyo", "" },
      { MP2011Tokyo, 2523, { JST, local_days{2011y/3/9} + 19h }, "Zepp Tokyo", "Tokyo", "" },
      { Mikunopolis, 2521, { PST, local_days{2011y/7/2} + 20h + 30min }, "Nokia Theatre", "Los Angeles", "" },
      { MP2011Sapporo, 2526, { JST, local_days{2011y/8/16} + 18h }, "Sapporo Education and Culture Hall", "Sapporo", "" },
      { MP2011Sapporo, 2526, { JST, local_days{2011y/8/17} + 16h }, "Sapporo Education and Culture Hall", "Sapporo", "" },
      { MP2011SG, 2527, { SINGAPORE_TZ, local_days{2011y/11/11} + 19h }, "Suntec Singapore Exhibition Hall 402", "Singapore", "" },
      { MP2012Tokyo, 4056, { JST, local_days{2012y/3/8} + 14h }, "Tokyo Dome City Hall", "Tokyo", "" },
      { MP2012Tokyo, 4056, { JST, local_days{2012y/3/8} + 19h }, "Tokyo Dome City Hall", "Tokyo", "" },
      { SANKYUGDF, 1413, { JST, local_days{2012y/3/9} + 14h }, "Tokyo Dome City Hall", "Tokyo", "" },
      { SANKYUGDF, 1413, { JST, local_days{2012y/3/9} + 19h }, "Tokyo Dome City Hall", "Tokyo", "", nullopt, { "Night" } },
      { MP2012HKTW, 2524, { HONGKONG_TZ, local_days{2012y/10/2} + 15h }, "KITEC Star Hall", "Hong Kong", "" },
      { MP2012HKTW, 2524, { HONGKONG_TZ, local_days{2012y/10/2} + 20h }, "KITEC Star Hall", "Hong Kong", "" },
      { MP2012HKTW, 2525, { TAIPEI_TZ, local_days{2012y/10/6} + 14h }, "Taipei Show Hall 2", "Taipei", "", nullopt, { "TW" } },
      { MP2012HKTW, 2525, { TAIPEI_TZ, local_days{2012y/10/6} + 19h }, "Taipei Show Hall 2", "Taipei", "", nullopt, { "TW" } },
      { MP2013Sapporo, 2510, { JST, local_days{2013y/2/9} + 13h }, "Sapporo Community Hall", "Sapporo", "" },
      { MP2013Sapporo, 2510, { JST, local_days{2013y/2/9} + 18h }, "Sapporo Community Hall", "Sapporo", "" },
      { MP2013Sapporo, 2510, { JST, local_days{2013y/2/10} + 12h }, "Sapporo Community Hall", "Sapporo", "" },
      { MP2013Sapporo, 2510, { JST, local_days{2013y/2/10} + 17h }, "Sapporo Community Hall", "Sapporo", "" },
      { MP2013Kansai, 2511, { JST, local_days{2013y/3/9} + 14h }, "Wakayama Big Whale", "Wakayama", "" },
      { MM2013, 2519, { JST, local_days{2013y/8/30} + 13h + 30min }, "Yokohama Arena", "Yokohama", "" },
      { MM2013, 2519, { JST, local_days{2013y/8/30} + 19h + 30min }, "Yokohama Arena", "Yokohama", "", nullopt, { "Night" } },
      /* One entry for all 14 shows that Miku opened, dated the first: which one
         somebody saw doesn't matter, so it has no city either */
      time_unknown({ GAGA, 7124, { EST, local_days{2014y/5/6} + 19h }, "Various", "", "" }),
      { ME2014IN, 1939, { JAKARTA_TZ, local_days{2014y/5/28} + 19h + 30min }, "Jakarta Convention Center", "Jakarta", "" },
      { ME2014IN, 1939, { JAKARTA_TZ, local_days{2014y/5/29} + 13h }, "Jakarta Convention Center", "Jakarta", "" },
      { ME2014IN, 1939, { JAKARTA_TZ, local_days{2014y/5/29} + 19h + 30min }, "Jakarta Convention Center", "Jakarta", "" },
      { MM2014, 2517, { JST, local_days{2014y/8/30} + 12h + 30min }, "INTEX Osaka Hall 5", "Osaka", "" },
      { MM2014, 2517, { JST, local_days{2014y/8/30} + 17h }, "INTEX Osaka Hall 5", "Osaka", "" },
      { MM2014, 2518, { JST, local_days{2014y/9/20} + 13h }, "Tokyo Metropolitan Gymnasium", "Tokyo", "" },
      { MM2014, 2518, { JST, local_days{2014y/9/20} + 18h }, "Tokyo Metropolitan Gymnasium", "Tokyo", "" },
      { ME2014LANY, 1937, { PST, local_days{2014y/10/11} + 19h }, "Nokia Theatre", "Los Angeles", "" },
      { ME2014LANY, 1937, { PST, local_days{2014y/10/12} + 12h + 30min }, "Nokia Theatre", "Los Angeles", "" },
      { ME2014LANY, 1938, { EST, local_days{2014y/10/17} + 20h + 30min }, "Hammerstein Ballroom", "New York", "" },
      { ME2014LANY, 1938, { EST, local_days{2014y/10/18} + 18h + 30min }, "Hammerstein Ballroom", "New York", "" },
      { SM2015, 3792, { JST, local_days{2015y/2/7} + 13h }, "Zepp Sapporo", "Sapporo", "" },
      { SM2015, 3792, { JST, local_days{2015y/2/7} + 19h }, "Zepp Sapporo", "Sapporo", "" },
      { SM2015, 3792, { JST, local_days{2015y/2/8} + 13h }, "Zepp Sapporo", "Sapporo", "" },
      { SM2015, 3792, { JST, local_days{2015y/2/8} + 18h }, "Zepp Sapporo", "Sapporo", "" },
      { ME2015, 1940, { SHANGHAI_TZ, local_days{2015y/6/27} + 12h }, "E-Sports Arena", "Shanghai", "" },
      { ME2015, 1940, { SHANGHAI_TZ, local_days{2015y/6/27} + 18h }, "E-Sports Arena", "Shanghai", "" },
      { ME2015, 1940, { SHANGHAI_TZ, local_days{2015y/6/28} + 12h }, "E-Sports Arena", "Shanghai", "" },
      { ME2015, 1940, { SHANGHAI_TZ, local_days{2015y/6/28} + 18h }, "E-Sports Arena", "Shanghai", "" },
      { MM2015, 2514, { JST, local_days{2015y/9/4} + 18h + 30min }, "Nippon Budokan", "Tokyo", "" },
      { MM2015, 2514, { JST, local_days{2015y/9/5} + 12h + 30min }, "Nippon Budokan", "Tokyo", "" },
      { MM2015, 2514, { JST, local_days{2015y/9/5} + 18h + 30min }, "Nippon Budokan", "Tokyo", "" },
      { ME2016JP, 1399, { JST, local_days{2016y/3/23} + 19h }, "Zepp Fukuoka", "Fukuoka", "" },
      { ME2016JP, 1399, { JST, local_days{2016y/3/24} + 19h }, "Zepp Fukuoka", "Fukuoka", "" },
      { ME2016JP, 1400, { JST, local_days{2016y/3/29} + 14h }, "Zepp Namba", "Osaka", "" },
      { ME2016JP, 1400, { JST, local_days{2016y/3/29} + 19h }, "Zepp Namba", "Osaka", "" },
      { ME2016JP, 1401, { JST, local_days{2016y/3/31} + 14h }, "Zepp Nagoya", "Nagoya", "" },
      { ME2016JP, 1401, { JST, local_days{2016y/3/31} + 19h }, "Zepp Nagoya", "Nagoya", "" },
      { ME2016JP, 1402, { JST, local_days{2016y/4/5} + 14h }, "Zepp Sapporo", "Sapporo", "" },
      { ME2016JP, 1402, { JST, local_days{2016y/4/5} + 19h }, "Zepp Sapporo", "Sapporo", "" },
      { ME2016JP, 1403, { JST, local_days{2016y/4/9} + 14h }, "Zepp Tokyo", "Tokyo", "" },
      { ME2016JP, 1403, { JST, local_days{2016y/4/9} + 19h }, "Zepp Tokyo", "Tokyo", "" },
      { ME2016JP, 1403, { JST, local_days{2016y/4/10} + 14h }, "Zepp Tokyo", "Tokyo", "" },
      { ME2016JP, 1403, { JST, local_days{2016y/4/10} + 19h }, "Zepp Tokyo", "Tokyo", "" },
      { ME2016NA, 1859, { PST, local_days{2016y/4/23} + 20h }, "WaMu Theater", "Seattle", "", nullopt, { "US/CA" } },
      { ME2016NA, 1930, { PST, local_days{2016y/4/30} + 13h + 30min }, "The Warfield", "San Francisco", "", nullopt, { "US/CA" } },
      { ME2016NA, 1930, { PST, local_days{2016y/4/30} + 20h }, "The Warfield", "San Francisco", "", nullopt, { "US/CA" } },
      { ME2016NA, 1931, { PST, local_days{2016y/5/6} + 20h }, "Microsoft Theater", "Los Angeles", "", nullopt, { "US/CA" } },
      { ME2016NA, 1932, { CST, local_days{2016y/5/14} + 20h }, "The Bomb Factory", "Dallas", "", nullopt, { "US/CA" } },
      { ME2016NA, 1933, { CST, local_days{2016y/5/17} + 20h }, "NRG Arena", "Houston", "", nullopt, { "US/CA" } },
      { ME2016NA, 1934, { TORONTO_TZ, local_days{2016y/5/20} + 20h }, "Sony Centre for the Performing Arts", "Toronto", "", nullopt, { "US/CA" } },
      { ME2016NA, 1935, { CST, local_days{2016y/5/25} + 19h + 30min }, "The Chicago Theatre", "Chicago", "", nullopt, { "US/CA" } },
      { ME2016NA, 1936, { EST, local_days{2016y/5/28} + 13h + 30min }, "Hammerstein Ballroom", "New York", "", nullopt, { "US/CA" } },
      { ME2016NA, 1936, { EST, local_days{2016y/5/28} + 20h }, "Hammerstein Ballroom", "New York", "", nullopt, { "US/CA" } },
      { ME2016NA, 1860, { MONTERREY_TZ, local_days{2016y/6/1} + 20h }, "Auditorio Banamex", "Monterrey", "", nullopt, { "Mexico" } },
      { ME2016NA, 1924, { MEXICO_CITY_TZ, local_days{2016y/6/4} + 14h + 30min }, "El Plaza Condesa", "Mexico City", "", nullopt, { "Mexico" } },
      { ME2016NA, 1924, { MEXICO_CITY_TZ, local_days{2016y/6/4} + 20h + 30min }, "El Plaza Condesa", "Mexico City", "", nullopt, { "Mexico" } },
      { ME2016NA, 1924, { MEXICO_CITY_TZ, local_days{2016y/6/5} + 14h + 30min }, "El Plaza Condesa", "Mexico City", "", nullopt, { "Mexico" } },
      known_as("Taipei", { ME2016TW, 1941, { TAIPEI_TZ, local_days{2016y/6/25} + 19h }, "New Taipei City Exhibition Hall", "New Taipei", "", nullopt, { "Night" } }),
      known_as("Taipei", { ME2016TW, 1941, { TAIPEI_TZ, local_days{2016y/6/26} + 14h }, "New Taipei City Exhibition Hall", "New Taipei", "", nullopt, { "Day" } }),
      known_as("Taipei", { ME2016TW, 1941, { TAIPEI_TZ, local_days{2016y/6/26} + 19h }, "New Taipei City Exhibition Hall", "New Taipei", "", nullopt, { "Night" } }),
      known_as("Tokyo", { MM2016, 1398, { JST, local_days{2016y/9/10} + 12h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "" }),
      known_as("Tokyo", { MM2016, 1398, { JST, local_days{2016y/9/10} + 18h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "" }),
      known_as("Tokyo", { MM2016, 1398, { JST, local_days{2016y/9/11} + 12h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "" }),
      known_as("Tokyo", { MM2016, 1398, { JST, local_days{2016y/9/11} + 18h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "" }),
      { ME2016CN, 1943, { SHANGHAI_TZ, local_days{2016y/12/3} + 13h }, "Shanghai Happy Valley", "Shanghai", "", nullopt, { "Shanghai" } },
      { ME2016CN, 1943, { SHANGHAI_TZ, local_days{2016y/12/3} + 18h + 30min }, "Shanghai Happy Valley", "Shanghai", "", nullopt, { "Shanghai" } },
      { ME2016CN, 1943, { SHANGHAI_TZ, local_days{2016y/12/4} + 13h }, "Shanghai Happy Valley", "Shanghai", "", nullopt, { "Shanghai" } },
      { ME2016CN, 1943, { SHANGHAI_TZ, local_days{2016y/12/4} + 18h + 30min }, "Shanghai Happy Valley", "Shanghai", "", nullopt, { "Shanghai" } },
      { ME2016CN, 1942, { SHANGHAI_TZ, local_days{2016y/12/10} + 13h }, "Beijing Exhibition Center", "Beijing", "", nullopt, { "Beijing" } },
      { ME2016CN, 1942, { SHANGHAI_TZ, local_days{2016y/12/10} + 18h + 30min }, "Beijing Exhibition Center", "Beijing", "", nullopt, { "Beijing" } },
      { ME2016CN, 1942, { SHANGHAI_TZ, local_days{2016y/12/11} + 13h }, "Beijing Exhibition Center", "Beijing", "", nullopt, { "Beijing" } },
      { ME2016CN, 1942, { SHANGHAI_TZ, local_days{2016y/12/11} + 18h + 30min }, "Beijing Exhibition Center", "Beijing", "", nullopt, { "Beijing" } },
      { KODO2017, 2947, { JST, local_days{2017y/3/4} + 19h }, "NHK Hall", "Tokyo", "" },
      { KODO2017, 2947, { JST, local_days{2017y/3/5} + 13h }, "NHK Hall", "Tokyo", "" },
      { KODO2017, 2947, { JST, local_days{2017y/3/5} + 19h }, "NHK Hall", "Tokyo", "" },
      known_as("Tokyo", { MM2017, 1397, { JST, local_days{2017y/9/1} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Day 1" } }),
      known_as("Tokyo", { MM2017, 1397, { JST, local_days{2017y/9/2} + 12h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Day 2", "Day 2&3" } }),
      known_as("Tokyo", { MM2017, 1397, { JST, local_days{2017y/9/2} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Day 2", "Day 2&3" } }),
      known_as("Tokyo", { MM2017, 1397, { JST, local_days{2017y/9/3} + 12h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Day 3", "Day 2&3" } }),
      known_as("Tokyo", { MM2017, 1397, { JST, local_days{2017y/9/3} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Day 3", "Day 2&3" } }),
      { MWY2017, 1619, { SHANGHAI_TZ, local_days{2017y/11/25} + 13h }, "Shanghai New International Expo Centre Hall E5", "Shanghai", "", nullopt, { "Day" } },
      { MWY2017, 1619, { SHANGHAI_TZ, local_days{2017y/11/25} + 18h + 30min }, "Shanghai New International Expo Centre Hall E5", "Shanghai", "", nullopt, { "Night" } },
      { ME2017MY, 1584, { KUALALUMPUR_TZ, local_days{2017y/12/16} + 20h }, "Axiata Arena", "Kuala Lumpur", "" },
      { SM2018, 1618, { JST, local_days{2018y/2/9} + 14h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 1" } },
      { SM2018, 1618, { JST, local_days{2018y/2/9} + 19h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 1" } },
      { SM2018, 1618, { JST, local_days{2018y/2/10} + 14h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 2" } },
      { SM2018, 1618, { JST, local_days{2018y/2/10} + 18h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 2" } },
      { KODO2018, 2948, { JST, local_days{2018y/6/2} + 13h }, "NHK Hall", "Tokyo", "" },
      { KODO2018, 2948, { JST, local_days{2018y/6/2} + 19h }, "NHK Hall", "Tokyo", "" },
      { KODO2018, 2948, { JST, local_days{2018y/6/3} + 13h }, "NHK Hall", "Tokyo", "" },
      { ME2018NA, 1673, { PST, local_days{2018y/6/29} + 20h }, "Microsoft Theater", "Los Angeles", "", nullopt, { "Set A", "US" } },
      { ME2018NA, 1674, { PST, local_days{2018y/7/1} + 20h }, "City National Civic", "San Jose", "", nullopt, { "Set B", "US" } },
      { ME2018NA, 1675, { CST, local_days{2018y/7/6} + 20h }, "The Bomb Factory", "Dallas", "", nullopt, { "Set A", "US" } },
      known_as("Austin", { ME2018NA, 1676, { CST, local_days{2018y/7/8} + 20h }, "H-E-B Center", "Cedar Park", "", nullopt, { "Set B", "US" } }),
      { ME2018NA, 1677, { EST, local_days{2018y/7/12} + 20h }, "The Anthem", "Washington", "", nullopt, { "Set A", "US" } },
      { ME2018NA, 1678, { EST, local_days{2018y/7/14} + 20h }, "Hammerstein Ballroom", "New York", "", nullopt, { "Set B", "US" } },
      { ME2018NA, 1925, { MEXICO_CITY_TZ, local_days{2018y/7/19} + 20h }, "Pepsi Center WTC", "Mexico City", "", nullopt, { "Set A", "Mexico" } },
      { MM2018, 1561, { JST, local_days{2018y/8/25} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Osaka" } },
      { MM2018, 1561, { JST, local_days{2018y/8/25} + 17h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Osaka" } },
      { MM2018, 1561, { JST, local_days{2018y/8/26} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Osaka" } },
      { MM2018, 1561, { JST, local_days{2018y/8/26} + 17h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Osaka" } },
      known_as("Tokyo", { MM2018, 1745, { JST, local_days{2018y/9/1} + 12h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo" } }),
      known_as("Tokyo", { MM2018, 1745, { JST, local_days{2018y/9/1} + 17h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo" } }),
      known_as("Tokyo", { MM2018, 1745, { JST, local_days{2018y/9/2} + 12h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo" } }),
      known_as("Tokyo", { MM2018, 1745, { JST, local_days{2018y/9/2} + 17h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo" } }),
      { MWY2018, 2085, { SHANGHAI_TZ, local_days{2018y/10/13} + 14h }, "M Space", "Beijing", "", nullopt, { "Beijing", "Except Beijing Night" } },
      { MWY2018, 2085, { SHANGHAI_TZ, local_days{2018y/10/13} + 19h + 30min }, "M Space", "Beijing", "", nullopt, { "Beijing" } },
      time_unknown({ MWY2018, 2086, { SHANGHAI_TZ, local_days{2018y/10/20} + 13h }, "Huaxi Live 528", "Chengdu", "", nullopt, { "Chengdu", "Chengdu&Shanghai", "Except Beijing Night" } }),
      time_unknown({ MWY2018, 2086, { SHANGHAI_TZ, local_days{2018y/10/20} + 18h }, "Huaxi Live 528", "Chengdu", "", nullopt, { "Chengdu", "Chengdu&Shanghai", "Except Beijing Night" } }),
      time_unknown({ MWY2018, 2087, { SHANGHAI_TZ, local_days{2018y/10/27} + 13h }, "1862 Theater", "Shanghai", "", nullopt, { "Shanghai", "Chengdu&Shanghai", "Except Beijing Night" } }),
      time_unknown({ MWY2018, 2087, { SHANGHAI_TZ, local_days{2018y/10/27} + 18h }, "1862 Theater", "Shanghai", "", nullopt, { "Shanghai", "Chengdu&Shanghai", "Except Beijing Night" } }),
      time_unknown({ MWY2018, 2087, { SHANGHAI_TZ, local_days{2018y/10/28} + 13h }, "1862 Theater", "Shanghai", "", nullopt, { "Shanghai", "Chengdu&Shanghai", "Except Beijing Night" } }),
      time_unknown({ MWY2018, 2087, { SHANGHAI_TZ, local_days{2018y/10/28} + 18h }, "1862 Theater", "Shanghai", "", nullopt, { "Shanghai", "Chengdu&Shanghai", "Except Beijing Night" } }),
      { ME2018EU, 1854, { PARIS_TZ, local_days{2018y/12/1} + 20h + 30min }, "La Seine Musicale", "Paris", "", nullopt, { "Paris", "Paris&London" } },
      { ME2018EU, 1855, { BERLIN_TZ, local_days{2018y/12/4} + 20h }, "Lanxess Arena", "Cologne", "", nullopt, { "Cologne" } },
      { ME2018EU, 1856, { LONDON_TZ, local_days{2018y/12/8} + 19h }, "Olympia London", "London", "", nullopt, { "London", "Paris&London" } },
      { SM2019, 2422, { JST, local_days{2019y/2/9} + 14h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 1" } },
      { SM2019, 2422, { JST, local_days{2019y/2/9} + 19h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 1" } },
      { SM2019, 2422, { JST, local_days{2019y/2/10} + 14h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 2" } },
      { SM2019, 2422, { JST, local_days{2019y/2/10} + 18h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Day 2" } },
      known_as("Taipei", { ME2019TWHK, 2489, { TAIPEI_TZ, local_days{2019y/5/11} + 14h }, "New Taipei City Exhibition Hall", "New Taipei", "", nullopt, { "Taipei" } }),
      known_as("Taipei", { ME2019TWHK, 2489, { TAIPEI_TZ, local_days{2019y/5/11} + 19h }, "New Taipei City Exhibition Hall", "New Taipei", "", nullopt, { "Taipei" } }),
      { ME2019TWHK, 2490, { HONGKONG_TZ, local_days{2019y/7/27} + 15h }, "Star Hall", "Hong Kong", "", nullopt, { "Hong Kong" } },
      { ME2019TWHK, 2490, { HONGKONG_TZ, local_days{2019y/7/27} + 20h }, "Star Hall", "Hong Kong", "", nullopt, { "Hong Kong" } },
      { MM2019, 2515, { JST, local_days{2019y/8/10} + 12h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka Day 1", "Day 1&3", "Osaka Day 1&Tokyo Day 1&2" } },
      { MM2019, 2515, { JST, local_days{2019y/8/10} + 17h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka Day 1", "Day 1&3", "Osaka Day 1&Tokyo Day 1&2" } },
      { MM2019, 2515, { JST, local_days{2019y/8/11} + 12h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka Day 2", "Day 2", "Osaka Day 2&Tokyo Day 3" } },
      { MM2019, 2515, { JST, local_days{2019y/8/11} + 17h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka Day 2", "Day 2", "Osaka Day 2&Tokyo Day 3" } },
      known_as("Tokyo", { MM2019, 2516, { JST, local_days{2019y/8/30} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Tokyo Day 1", "Day 1&3", "Tokyo Day 1&3", "Osaka Day 1&Tokyo Day 1&2" } }),
      known_as("Tokyo", { MM2019, 2516, { JST, local_days{2019y/8/31} + 12h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Tokyo Day 2", "Day 2", "Osaka Day 1&Tokyo Day 1&2" } }),
      known_as("Tokyo", { MM2019, 2516, { JST, local_days{2019y/8/31} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Tokyo Day 2", "Day 2", "Osaka Day 1&Tokyo Day 1&2" } }),
      known_as("Tokyo", { MM2019, 2516, { JST, local_days{2019y/9/1} + 12h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Tokyo Day 3", "Day 1&3", "Tokyo Day 1&3", "Osaka Day 2&Tokyo Day 3" } }),
      known_as("Tokyo", { MM2019, 2516, { JST, local_days{2019y/9/1} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Tokyo Day 3", "Day 1&3", "Tokyo Day 1&3", "Osaka Day 2&Tokyo Day 3" } }),
      { MWY2019, 3752, { SHANGHAI_TZ, local_days{2019y/11/2} + 14h }, "1862 Theater", "Shanghai", "", nullopt, { "Set A" } },
      { MWY2019, 3752, { SHANGHAI_TZ, local_days{2019y/11/2} + 19h }, "1862 Theater", "Shanghai", "", nullopt, { "Set A" } },
      { MWY2019, 3752, { SHANGHAI_TZ, local_days{2019y/11/3} + 14h }, "1862 Theater", "Shanghai", "", nullopt, { "Set A" } },
      { MWY2019, 3752, { SHANGHAI_TZ, local_days{2019y/11/3} + 19h }, "1862 Theater", "Shanghai", "", nullopt, { "Set A" } },
      { MWY2019, 3753, { SHANGHAI_TZ, local_days{2019y/11/9} + 19h }, "Huaxi Live 528 M Space", "Chengdu", "", nullopt, { "Set B" } },
      { MWY2019, 3754, { SHANGHAI_TZ, local_days{2019y/11/16} + 14h }, "M Space", "Beijing", "", nullopt, { "Set A" } },
      { MWY2019, 3754, { SHANGHAI_TZ, local_days{2019y/11/16} + 19h }, "M Space", "Beijing", "", nullopt, { "Set A" } },
      { MWY2019, 3755, { SHANGHAI_TZ, local_days{2019y/11/23} + 14h }, "Guangzhou Opera House", "Guangzhou", "", nullopt, { "Set B" } },
      { MWY2019, 3755, { SHANGHAI_TZ, local_days{2019y/11/23} + 19h }, "Guangzhou Opera House", "Guangzhou", "", nullopt, { "Set B" } },
      { MWY2019, 3755, { SHANGHAI_TZ, local_days{2019y/11/24} + 19h }, "Guangzhou Opera House", "Guangzhou", "", nullopt, { "Set B" } },
      { ME2020EU, 2786, { LONDON_TZ, local_days{2020y/1/11} + 20h + 30min }, "O2 Academy Brixton", "London", "", nullopt, { "Set A", "London&Paris&Berlin" } },
      { ME2020EU, 2787, { PARIS_TZ, local_days{2020y/1/16} + 20h }, "Zénith Paris", "Paris", "", nullopt, { "Set B", "London&Paris&Berlin" } },
      { ME2020EU, 2788, { BERLIN_TZ, local_days{2020y/1/20} + 20h }, "Verti Music Hall", "Berlin", "", nullopt, { "Set A", "London&Paris&Berlin" } },
      { ME2020EU, 2789, { AMSTERDAM_TZ, local_days{2020y/1/24} + 20h }, "Ziggo Dome", "Amsterdam", "", nullopt, { "Set B", "Amsterdam&Barcelona" } },
      { ME2020EU, 2790, { MADRID_TZ, local_days{2020y/1/28} + 20h }, "Sant Jordi Club", "Barcelona", "", nullopt, { "Set A", "Amsterdam&Barcelona" } },
      online({ ZERO, 2939, { JST, local_days{2020y/8/9} + 19h }, "Niconico", "Online", "" }),
      online({ GALAXY2020, 2952, { JST, local_days{2020y/9/26} + 19h }, "INSPIX LIVE", "Online", "" }),
      online({ GALAXY2020, 2952, { JST, local_days{2020y/9/27} + 19h }, "INSPIX LIVE", "Online", "" }),
      { MM2020, 2758, { JST, local_days{2020y/11/28} + 11h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 1" } },
      { MM2020, 2758, { JST, local_days{2020y/11/28} + 15h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 1" } },
      { MM2020, 2758, { JST, local_days{2020y/11/28} + 19h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 1" } },
      { MM2020, 2758, { JST, local_days{2020y/11/29} + 11h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 2", "Day 2", "Osaka Day 2&Tokyo Day 3" } },
      { MM2020, 2758, { JST, local_days{2020y/11/29} + 15h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 2", "Day 2", "Osaka Day 2&Tokyo Day 3" } },
      { MM2020, 2758, { JST, local_days{2020y/11/29} + 19h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Osaka", "Osaka Day 2", "Day 2", "Osaka Day 2&Tokyo Day 3" } },
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/18} + 19h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 1" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/19} + 11h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 2", "Day 2" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/19} + 15h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 2", "Day 2" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/19} + 19h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 2", "Day 2" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/20} + 11h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 3", "Osaka Day 2&Tokyo Day 3" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/20} + 15h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 3", "Osaka Day 2&Tokyo Day 3" } }),
      known_as("Tokyo", { MM2020, 2759, { JST, local_days{2020y/12/20} + 19h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Tokyo", "Tokyo Day 3", "Osaka Day 2&Tokyo Day 3" } }),
      online({ MWY2020, 3250, { SHANGHAI_TZ, local_days{2020y/12/25} + 19h + 30min }, "bilibili", "Online", "" }),
      online({ ME2021, 3224, { JST, local_days{2021y/6/6} + 12h + 30min }, "YouTube and Twitch", "Online", "" }),
      online({ ME2021, 3224, { JST, local_days{2021y/6/6} + 19h + 30min }, "YouTube and Twitch", "Online", "" }),
      online({ ME2021, 3224, { JST, local_days{2021y/6/6} + 23h + 30min }, "YouTube and Twitch", "Online", "" }),
      { MM2021, 3305, { JST, local_days{2021y/10/22} + 18h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Set A", "Day 1" } },
      { MM2021, 3305, { JST, local_days{2021y/10/23} + 13h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Set B", "Day 2" } },
      { MM2021, 3305, { JST, local_days{2021y/10/23} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Set B", "Day 2" } },
      { MM2021, 3305, { JST, local_days{2021y/10/24} + 13h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Set A", "Day 3" } },
      { MM2021, 3305, { JST, local_days{2021y/10/24} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Set A", "Day 3" } },
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/5} + 13h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set B", "Day 1" } }),
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/5} + 18h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set B", "Day 1" } }),
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/6} + 13h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set A", "Day 2" } }),
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/6} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set A", "Day 2" } }),
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/7} + 13h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set B", "Day 3" } }),
      known_as("Tokyo", { MM2021, 3306, { JST, local_days{2021y/11/7} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Set B", "Day 3" } }),
      online({ GALAXY2021, 3979, { JST, local_days{2021y/12/18} + 18h }, "INSPIX LIVE", "Online", "" }),
      online({ GALAXY2021, 3979, { JST, local_days{2021y/12/19} + 18h }, "INSPIX LIVE", "Online", "" }),
      online({ MWY2021, 4058, { SHANGHAI_TZ, local_days{2021y/12/25} + 18h }, "bilibili", "Online", "" }),
      online({ MEREWIND, 4114, { JST, local_days{2022y/6/5} + 12h + 30min }, "YouTube and Twitch", "Online", "" }),
      online({ MEREWIND, 4114, { JST, local_days{2022y/6/5} + 19h + 30min }, "YouTube and Twitch", "Online", "" }),
      online({ MEREWIND, 4114, { JST, local_days{2022y/6/5} + 23h + 30min }, "YouTube and Twitch", "Online", "" }),
      { KAGA14, 4161, { JST, local_days{2022y/7/7} + 14h }, "Toyosu PIT", "Tokyo", "", nullopt, { "Rin Party", "Except Len Party" } },
      { KAGA14, 4161, { JST, local_days{2022y/7/7} + 19h }, "Toyosu PIT", "Tokyo", "", nullopt, { "Rin&Len Party", "Except Rin Party", "Except Len Party" } },
      { KAGA14, 4161, { JST, local_days{2022y/7/8} + 14h }, "Toyosu PIT", "Tokyo", "", nullopt, { "Len Party", "Except Rin Party" } },
      { KAGA14, 4161, { JST, local_days{2022y/7/8} + 19h }, "Toyosu PIT", "Tokyo", "", nullopt, { "Rin&Len Party", "Except Rin Party", "Except Len Party" } },
      { MM2022, 4233, { JST, local_days{2022y/8/12} + 18h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 1", "Day 1&3" } },
      { MM2022, 4233, { JST, local_days{2022y/8/13} + 13h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 2" } },
      { MM2022, 4233, { JST, local_days{2022y/8/13} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 2" } },
      { MM2022, 4233, { JST, local_days{2022y/8/14} + 13h }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 3", "Day 1&3" } },
      { MM2022, 4233, { JST, local_days{2022y/8/14} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 3", "Day 1&3" } },
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/2} + 13h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 1", "Day 1&3" } }),
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/2} + 18h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 1", "Day 1&3" } }),
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/3} + 13h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 2" } }),
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/3} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 2" } }),
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/4} + 13h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 3", "Day 1&3" } }),
      known_as("Tokyo", { MM2022, 4234, { JST, local_days{2022y/9/4} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 3", "Day 1&3" } }),
      online({ MEREWINDPLUS, 4490, { JST, local_days{2022y/11/6} + 10h + 30min }, "YouTube and Twitch", "Online", "" }),
      online({ MEREWINDPLUS, 4490, { JST, local_days{2022y/11/6} + 17h + 30min }, "YouTube and Twitch", "Online", "" }),
      { MM10Sapporo, 4235, { JST, local_days{2023y/2/4} + 12h + 30min }, "Sapporo Cultural Arts Theater hitaru", "Sapporo", "", nullopt, { "Day 1" } },
      { MM10Sapporo, 4235, { JST, local_days{2023y/2/4} + 16h }, "Sapporo Cultural Arts Theater hitaru", "Sapporo", "", nullopt, { "Day 1" } },
      { MM10Sapporo, 4235, { JST, local_days{2023y/2/5} + 12h + 30min }, "Sapporo Cultural Arts Theater hitaru", "Sapporo", "", nullopt, { "Day 2" } },
      { MM10Sapporo, 4235, { JST, local_days{2023y/2/5} + 16h }, "Sapporo Cultural Arts Theater hitaru", "Sapporo", "", nullopt, { "Night 2" } },
      { Thunderbolt, 4765, { JST, local_days{2023y/2/23} + 13h }, "Zepp Nagoya", "Nagoya", "", nullopt, { "Set A", "Nagoya" } },
      { Thunderbolt, 4765, { JST, local_days{2023y/2/23} + 18h }, "Zepp Nagoya", "Nagoya", "", nullopt, { "Set A", "Nagoya" } },
      { Thunderbolt, 4766, { JST, local_days{2023y/3/4} + 13h }, "Zepp Namba", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { Thunderbolt, 4766, { JST, local_days{2023y/3/4} + 18h }, "Zepp Namba", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { Thunderbolt, 4767, { JST, local_days{2023y/3/11} + 18h }, "Zepp Fukuoka", "Fukuoka", "", nullopt, { "Set A", "Fukuoka" } },
      { Thunderbolt, 4768, { JST, local_days{2023y/3/18} + 13h }, "Zepp DiverCity", "Tokyo", "", nullopt, { "Set B", "Tokyo Day 1" } },
      { Thunderbolt, 4768, { JST, local_days{2023y/3/18} + 18h }, "Zepp DiverCity", "Tokyo", "", nullopt, { "Set B", "Tokyo Day 1" } },
      { Thunderbolt, 4768, { JST, local_days{2023y/3/19} + 13h }, "Zepp DiverCity", "Tokyo", "", nullopt, { "Set A", "Tokyo Day 2" } },
      { Thunderbolt, 4768, { JST, local_days{2023y/3/19} + 18h }, "Zepp DiverCity", "Tokyo", "", nullopt, { "Set A", "Tokyo Day 2" } },
      { Thunderbolt, 4769, { JST, local_days{2023y/3/25} + 18h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Set B", "Sapporo" } },
      { KODO2023, 5910, { JST, local_days{2023y/6/3} + 13h }, "NHK Hall", "Tokyo", "", nullopt, { "Day 1" } },
      { KODO2023, 5910, { JST, local_days{2023y/6/3} + 19h }, "NHK Hall", "Tokyo", "", nullopt, { "Day 1" } },
      { KODO2023, 5910, { JST, local_days{2023y/6/4} + 13h }, "NHK Hall", "Tokyo", "", nullopt, { "Day 2" } },
      { MM2023, 6045, { JST, local_days{2023y/8/11} + 13h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 1", "Set A" } },
      { MM2023, 6045, { JST, local_days{2023y/8/11} + 18h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 1", "Set B" } },
      { MM2023, 6045, { JST, local_days{2023y/8/12} + 12h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 2", "Set B" } },
      { MM2023, 6045, { JST, local_days{2023y/8/12} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 2", "Set A" } },
      { MM2023, 6045, { JST, local_days{2023y/8/13} + 12h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 3", "Set A" } },
      { MM2023, 6045, { JST, local_days{2023y/8/13} + 17h + 30min }, "INTEX Osaka Hall 5A", "Osaka", "", nullopt, { "Day 3", "Set B" } },
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/1} + 13h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 1", "Set A" } }),
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/1} + 18h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 1", "Set B" } }),
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/2} + 12h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 2", "Set B" } }),
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/2} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 2", "Set A" } }),
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/3} + 12h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 3", "Set A" } }),
      known_as("Tokyo", { MM2023, 6046, { JST, local_days{2023y/9/3} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day 3", "Set B" } }),
      online({ ME2023VR, 5751, { JST, local_days{2023y/11/12} + 11h }, "YouTube and Twitch", "Online", "" }),
      online({ ME2023VR, 5751, { JST, local_days{2023y/11/12} + 17h }, "YouTube and Twitch", "Online", "" }),
      online({ ME2023VR, 5751, { JST, local_days{2023y/11/12} + 21h }, "YouTube and Twitch", "Online", "" }),
      online({ MK15, 6539, { JST, local_days{2024y/2/24} + 19h }, "YouTube", "Online", "" }),
      { MIKUFES24, 6986, { JST, local_days{2024y/3/31} + 17h + 30min }, "Nippon Budokan", "Tokyo", "" },
      { ME2024NA, 6516, { VANCOUVER_TZ, local_days{2024y/4/4} + 20h }, "Thunderbird Arena", "Vancouver", "", nullopt, { "Set A" } },
      { ME2024NA, 6517, { PST, local_days{2024y/4/6} + 20h }, "Keller Auditorium", "Portland", "", nullopt, { "Set B" } },
      { ME2024NA, 6518, { PST, local_days{2024y/4/8} + 20h }, "San Jose Civic", "San Jose", "", nullopt, { "Set C", "Set C&Mexico" } },
      { ME2024NA, 6518, { PST, local_days{2024y/4/9} + 20h }, "San Jose Civic", "San Jose", "", nullopt, { "Set A" } },
      known_as("Phoenix", { ME2024NA, 6519, { PHOENIX_TZ, local_days{2024y/4/14} + 20h }, "Mullett Arena", "Tempe", "", nullopt, { "Set B" } }),
      known_as("Phoenix", { ME2024NA, 6519, { PHOENIX_TZ, local_days{2024y/4/15} + 20h }, "Mullett Arena", "Tempe", "", nullopt, { "Set C", "Set C&Mexico" } }),
      { ME2024NA, 7186, { PST, local_days{2024y/4/17} + 20h }, "Shrine Auditorium", "Los Angeles", "", nullopt, { "Set A" } },
      { ME2024NA, 6520, { DENVER_TZ, local_days{2024y/4/21} + 20h }, "Mission Ballroom", "Denver", "", nullopt, { "Set B" } },
      { ME2024NA, 6520, { DENVER_TZ, local_days{2024y/4/22} + 20h }, "Mission Ballroom", "Denver", "", nullopt, { "Set C", "Set C&Mexico" } },
      { ME2024NA, 6521, { CST, local_days{2024y/4/24} + 20h }, "The Factory in Deep Ellum", "Dallas", "", nullopt, { "Set A" } },
      { ME2024NA, 6521, { CST, local_days{2024y/4/25} + 20h }, "The Factory in Deep Ellum", "Dallas", "", nullopt, { "Set B" } },
      known_as("Austin", { ME2024NA, 6522, { CST, local_days{2024y/4/27} + 20h }, "H-E-B Center", "Cedar Park", "", nullopt, { "Set C", "Set C&Mexico" } }),
      { ME2024NA, 6523, { EST, local_days{2024y/4/30} + 20h }, "Gateway Center Arena", "Atlanta", "", nullopt, { "Set A" } },
      { ME2024NA, 6524, { EST, local_days{2024y/5/2} + 20h }, "Walt Disney Theater", "Orlando", "", nullopt, { "Set B" } },
      { ME2024NA, 6525, { EST, local_days{2024y/5/5} + 20h }, "The Anthem", "Washington", "", nullopt, { "Set C", "Set C&Mexico" } },
      { ME2024NA, 6526, { EST, local_days{2024y/5/7} + 20h }, "Prudential Center", "Newark", "", nullopt, { "Set A" } },
      { ME2024NA, 6527, { EST, local_days{2024y/5/9} + 20h }, "The Wang Theatre", "Boston", "", nullopt, { "Set B" } },
      { ME2024NA, 6528, { DETROIT_TZ, local_days{2024y/5/12} + 20h }, "Fisher Theatre", "Detroit", "", nullopt, { "Set C", "Set C&Mexico" } },
      { ME2024NA, 6529, { CST, local_days{2024y/5/14} + 20h }, "Auditorium Theatre", "Chicago", "", nullopt, { "Set A" } },
      { ME2024NA, 6530, { TORONTO_TZ, local_days{2024y/5/16} + 20h }, "Coca-Cola Coliseum", "Toronto", "", nullopt, { "Set B" } },
      { ME2024NA, 6531, { MEXICO_CITY_TZ, local_days{2024y/5/21} + 20h }, "Pepsi Center WTC", "Mexico City", "", nullopt, { "Mexico", "Set C&Mexico" } },
      known_as("Week 1", { Coachella24, 7295, { PST, local_days{2024y/4/12} + 21h + 50min }, "Mojave Stage, Empire Polo Club", "Indio", "", 50min }),
      known_as("Week 2", { Coachella24, 7388, { PST, local_days{2024y/4/19} + 21h + 50min }, "Mojave Stage, Empire Polo Club", "Indio", "", 50min }),
      { MWY2024, 7673, { SHANGHAI_TZ, local_days{2024y/7/13} + 14h }, "The New Bund 31", "Shanghai", "", nullopt, { "Shanghai Day 1" } },
      { MWY2024, 7673, { SHANGHAI_TZ, local_days{2024y/7/13} + 19h }, "The New Bund 31", "Shanghai", "", nullopt, { "Shanghai Day 1" } },
      { MWY2024, 7673, { SHANGHAI_TZ, local_days{2024y/7/14} + 14h }, "The New Bund 31", "Shanghai", "", nullopt, { "Shanghai Day 2" } },
      { MWY2024, 7673, { SHANGHAI_TZ, local_days{2024y/7/14} + 19h }, "The New Bund 31", "Shanghai", "", nullopt, { "Shanghai Day 2" } },
      { MWY2024, 7675, { SHANGHAI_TZ, local_days{2024y/7/20} + 14h }, "M Space", "Beijing", "", nullopt, { "Beijing Day 1" } },
      { MWY2024, 7675, { SHANGHAI_TZ, local_days{2024y/7/20} + 19h }, "M Space", "Beijing", "", nullopt, { "Beijing Day 1" } },
      { MWY2024, 7675, { SHANGHAI_TZ, local_days{2024y/7/21} + 19h }, "M Space", "Beijing", "", nullopt, { "Beijing Day 2" } },
      { MWY2024, 7674, { SHANGHAI_TZ, local_days{2024y/7/27} + 14h }, "Guangdong Art Theatre", "Guangzhou", "", nullopt, { "Guangzhou Day 1" } },
      { MWY2024, 7674, { SHANGHAI_TZ, local_days{2024y/7/27} + 19h }, "Guangdong Art Theatre", "Guangzhou", "", nullopt, { "Guangzhou Day 1" } },
      { MWY2024, 7674, { SHANGHAI_TZ, local_days{2024y/7/28} + 14h }, "Guangdong Art Theatre", "Guangzhou", "", nullopt, { "Guangzhou Day 2" } },
      { MWY2024, 7674, { SHANGHAI_TZ, local_days{2024y/7/28} + 19h }, "Guangdong Art Theatre", "Guangzhou", "", nullopt, { "Guangzhou Day 2" } },
      { MM2024, 7214, { JST, local_days{2024y/8/17} + 13h }, "Fukuoka Sunpalace", "Fukuoka", "", nullopt, { "Set A", "Fukuoka" } },
      { MM2024, 7214, { JST, local_days{2024y/8/17} + 17h + 30min }, "Fukuoka Sunpalace", "Fukuoka", "", nullopt, { "Set A", "Fukuoka" } },
      { MM2024, 7214, { JST, local_days{2024y/8/18} + 12h }, "Fukuoka Sunpalace", "Fukuoka", "", nullopt, { "Set B", "Fukuoka" } },
      { MM2024, 7214, { JST, local_days{2024y/8/18} + 16h + 30min }, "Fukuoka Sunpalace", "Fukuoka", "", nullopt, { "Set B", "Fukuoka" } },
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/8/30} + 13h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set A", "Tokyo" } }),
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/8/30} + 17h + 30min }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set A", "Tokyo" } }),
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/8/31} + 12h + 30min }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set B", "Tokyo" } }),
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/8/31} + 17h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set B", "Tokyo" } }),
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/9/1} + 12h }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set A", "Tokyo" } }),
      known_as("Tokyo", { MM2024, 7215, { JST, local_days{2024y/9/1} + 16h + 30min }, "Makuhari Messe International Exhibition Hall 3", "Chiba", "", nullopt, { "Set A", "Tokyo" } }),
      { MM2024, 7217, { JST, local_days{2024y/10/12} + 13h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { MM2024, 7217, { JST, local_days{2024y/10/12} + 17h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { MM2024, 7217, { JST, local_days{2024y/10/13} + 12h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set A", "Osaka" } },
      { MM2024, 7217, { JST, local_days{2024y/10/13} + 17h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set A", "Osaka" } },
      { MM2024, 7217, { JST, local_days{2024y/10/14} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { MM2024, 7217, { JST, local_days{2024y/10/14} + 16h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Set B", "Osaka" } },
      { ME2024EU, 7266, { LONDON_TZ, local_days{2024y/10/26} + 20h }, "OVO Arena Wembley", "London", "", nullopt, { "Set A" } },
      { ME2024EU, 7267, { BRUSSELS_TZ, local_days{2024y/10/28} + 20h }, "ING Arena", "Brussels", "", nullopt, { "Set B", "B&C" } },
      { ME2024EU, 7268, { PARIS_TZ, local_days{2024y/10/29} + 20h }, "Zénith Paris", "Paris", "", nullopt, { "Set C", "B&C" } },
      { ME2024EU, 7269, { AMSTERDAM_TZ, local_days{2024y/10/30} + 20h }, "AFAS Live", "Amsterdam", "", nullopt, { "Set A" } },
      { ME2024EU, 7270, { DUSSELDORF_TZ, local_days{2024y/11/1} + 20h }, "Mitsubishi Electric Halle", "Düsseldorf", "", nullopt, { "Set B", "B&C" } },
      { ME2024EU, 7271, { BERLIN_TZ, local_days{2024y/11/2} + 20h }, "Uber Eats Music Hall", "Berlin", "", nullopt, { "Set C", "B&C" } },
      { ME2024NZAU, 7765, { AUCKLAND_TZ, local_days{2024y/11/15} + 20h }, "Spark Arena", "Auckland", "", nullopt, { "Set A" } },
      { ME2024NZAU, 7766, { BRISBANE_TZ, local_days{2024y/11/18} + 20h }, "Brisbane Convention & Exhibition Centre", "Brisbane", "", nullopt, { "Set B", "B&C" } },
      { ME2024NZAU, 7767, { SYDNEY_TZ, local_days{2024y/11/20} + 20h }, "ICC Sydney Theatre", "Sydney", "", nullopt, { "Set C", "B&C" } },
      { ME2024NZAU, 7768, { MELBOURNE_TZ, local_days{2024y/11/22} + 20h }, "John Cain Arena", "Melbourne", "", nullopt, { "Set A" } },
      { ME2024NZAU, 7769, { PERTH_TZ, local_days{2024y/11/26} + 20h }, "RAC Arena", "Perth", "", nullopt, { "Set B", "B&C" } },
      { Blooming, 8380, { JST, local_days{2025y/4/19} + 13h }, "Zepp Namba", "Osaka", "", nullopt, { "Set A", "Osaka" } },
      { Blooming, 8380, { JST, local_days{2025y/4/19} + 18h }, "Zepp Namba", "Osaka", "", nullopt, { "Set A", "Osaka" } },
      { Blooming, 8381, { JST, local_days{2025y/4/26} + 13h }, "Zepp Nagoya", "Nagoya", "", nullopt, { "Set B", "Nagoya" } },
      { Blooming, 8381, { JST, local_days{2025y/4/26} + 18h }, "Zepp Nagoya", "Nagoya", "", nullopt, { "Set B", "Nagoya" } },
      { Blooming, 8382, { JST, local_days{2025y/4/29} + 13h }, "Zepp Fukuoka", "Fukuoka", "", nullopt, { "Set A", "Fukuoka" } },
      { Blooming, 8382, { JST, local_days{2025y/4/29} + 18h }, "Zepp Fukuoka", "Fukuoka", "", nullopt, { "Set A", "Fukuoka" } },
      { Blooming, 8383, { JST, local_days{2025y/5/2} + 13h }, "Zepp Haneda", "Tokyo", "", nullopt, { "Set B", "Tokyo Day 1" } },
      { Blooming, 8383, { JST, local_days{2025y/5/2} + 18h }, "Zepp Haneda", "Tokyo", "", nullopt, { "Set B", "Tokyo Day 1" } },
      { Blooming, 8383, { JST, local_days{2025y/5/3} + 13h }, "Zepp Haneda", "Tokyo", "", nullopt, { "Set A", "Tokyo Day 2" } },
      { Blooming, 8383, { JST, local_days{2025y/5/3} + 18h }, "Zepp Haneda", "Tokyo", "", nullopt, { "Set A", "Tokyo Day 2" } },
      { Blooming, 8384, { JST, local_days{2025y/5/6} + 13h }, "Rexxam Hall", "Takamatsu", "", nullopt, { "Set B", "Takamatsu" } },
      { Blooming, 8385, { JST, local_days{2025y/5/17} + 18h }, "Zepp Sapporo", "Sapporo", "", nullopt, { "Set A", "Sapporo" } },
      { Blooming, 8386, { JST, local_days{2025y/5/31} + 13h }, "Naha Cultural Arts Theater NAHArt", "Naha", "", nullopt, { "Set B", "Naha" } },
      { Blooming, 8386, { JST, local_days{2025y/5/31} + 17h + 30min }, "Naha Cultural Arts Theater NAHArt", "Naha", "", nullopt, { "Set B", "Naha" } },
      { MM2025, 8768, { JST, local_days{2025y/8/1} + 17h }, "Sendai Sunplaza", "Sendai", "", nullopt, { "Night", "Sendai" } },
      { MM2025, 8768, { JST, local_days{2025y/8/2} + 12h }, "Sendai Sunplaza", "Sendai", "", nullopt, { "Day", "Sendai" } },
      { MM2025, 8768, { JST, local_days{2025y/8/2} + 16h + 30min }, "Sendai Sunplaza", "Sendai", "", nullopt, { "Night", "Sendai" } },
      { MM2025, 8768, { JST, local_days{2025y/8/3} + 12h }, "Sendai Sunplaza", "Sendai", "", nullopt, { "Day", "Sendai" } },
      { MM2025, 8768, { JST, local_days{2025y/8/3} + 16h + 30min }, "Sendai Sunplaza", "Sendai", "", nullopt, { "Night", "Sendai" } },
      { MM2025, 8769, { JST, local_days{2025y/8/9} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Day", "Osaka" } },
      { MM2025, 8769, { JST, local_days{2025y/8/9} + 16h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Night", "Osaka" } },
      { MM2025, 8769, { JST, local_days{2025y/8/10} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Day", "Osaka" } },
      { MM2025, 8769, { JST, local_days{2025y/8/10} + 16h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Night", "Osaka" } },
      { MM2025, 8769, { JST, local_days{2025y/8/11} + 12h }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Day", "Osaka" } },
      { MM2025, 8769, { JST, local_days{2025y/8/11} + 16h + 30min }, "INTEX Osaka Hall 5", "Osaka", "", nullopt, { "Night", "Osaka" } },
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/29} + 12h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/29} + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Night", "Tokyo" } }),
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/30} + 12h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/30} + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Night", "Tokyo" } }),
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/31} + 12h }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2025, 8770, { JST, local_days{2025y/8/31} + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba", "", nullopt, { "Night", "Tokyo" } }),
      { ME2025, 9341, { BANGKOK_TZ, local_days{2025y/11/5} + 20h }, "UOB LIVE", "Bangkok", "", nullopt, { "Set A" } },
      { ME2025, 9348, { HONGKONG_TZ, local_days{2025y/11/8} + 20h }, "AsiaWorld-Arena", "Hong Kong", "", nullopt, { "Set B" } },
      { ME2025, 9349, { JAKARTA_TZ, local_days{2025y/11/12} + 20h }, "Tennis Indoor Senayan", "Jakarta", "", nullopt, { "Set A" } },
      { ME2025, 9350, { MANILA_TZ, local_days{2025y/11/16} + 20h }, "SM Mall of Asia Arena", "Manila", "", nullopt, { "Set B" } },
      { ME2025, 9351, { SINGAPORE_TZ, local_days{2025y/11/19} + 20h }, "The Star Theatre", "Singapore", "", nullopt, { "Set A" } },
      { ME2025, 9352, { KUALALUMPUR_TZ, local_days{2025y/11/22} + 19h + 30min }, "Idea Live KL", "Kuala Lumpur", "", nullopt, { "Set B" } },
      { ME2025, 9555, { TAIPEI_TZ, local_days{2025y/11/26} + 19h + 30min }, "Taipei Arena", "Taipei", "", nullopt, { "Set A" } },
      { ME2025, 9353, { SEOUL_TZ, local_days{2025y/11/29} + 19h }, "Hwajeong Gymnasium", "Seoul", "", nullopt, { "Set B" } },
      { ME2025, 9353, { SEOUL_TZ, local_days{2025y/11/30} + 16h }, "Hwajeong Gymnasium", "Seoul", "", nullopt, { "Set A" } },
      { MWY2025, 9644, { SHANGHAI_TZ, local_days{2025y/12/20} + 14h }, "Shanghai Jing'an Sports Center", "Shanghai", "", nullopt, { "Day 1" } },
      { MWY2025, 9644, { SHANGHAI_TZ, local_days{2025y/12/20} + 19h }, "Shanghai Jing'an Sports Center", "Shanghai", "", nullopt, { "Night 1" } },
      { MWY2025, 9644, { SHANGHAI_TZ, local_days{2025y/12/21} + 14h }, "Shanghai Jing'an Sports Center", "Shanghai", "", nullopt, { "Day 2" } },
      { MWY2025, 9644, { SHANGHAI_TZ, local_days{2025y/12/21} + 19h }, "Shanghai Jing'an Sports Center", "Shanghai", "", nullopt, { "Night 2" } },
      { LAWSON, 9642, { JST, local_days{2026y/1/17} + 14h }, "Yokohama Arena", "Yokohama", "", nullopt, { "Day 1" } },
      { LAWSON, 9642, { JST, local_days{2026y/1/17} + 19h }, "Yokohama Arena", "Yokohama", "", nullopt, { "Night 1" } },
      { LAWSON, 9642, { JST, local_days{2026y/1/18} + 14h }, "Yokohama Arena", "Yokohama", "", nullopt, { "Day 2" } },
      { DECO, 9401, { JST, local_days{2026y/2/14} + 12h }, "Yoyogi National Gymnasium", "Tokyo", "", nullopt, { "Day" } },
      { DECO, 9401, { JST, local_days{2026y/2/14} + 18h }, "Yoyogi National Gymnasium", "Tokyo", "", nullopt, { "Night" } },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/20}  + 12h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/20}  + 18h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/21}  + 12h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/21}  + 18h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/22}  + 12h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { VOLTAGE,  9613,  { JST,            local_days{2026y/3/22}  + 18h }, "LaLa arena TOKYO-BAY",                    "Funabashi",    "https://maps.app.goo.gl/xFEqpXcYepPaVM237" },
      { ME2026NA, 9811,  { CHICAGO_TZ,     local_days{2026y/4/12}  + 20h }, "The Auditorium",                          "Chicago",      "https://maps.app.goo.gl/P28CZKX5aN67CzDd6", nullopt, { "Set A" } },
      { ME2026NA, 9811,  { CHICAGO_TZ,     local_days{2026y/4/13}  + 20h }, "The Auditorium",                          "Chicago",      "https://maps.app.goo.gl/P28CZKX5aN67CzDd6", nullopt, { "Set B" } },
      { ME2026NA, 9812,  { DENVER_TZ,      local_days{2026y/4/15}  + 20h }, "Mission Ballroom",                        "Denver",       "https://maps.app.goo.gl/B4yZexmBzc517P3F7", nullopt, { "Set C" } },
      { ME2026NA, 9813,  { VANCOUVER_TZ,   local_days{2026y/4/18}  + 20h }, "Doug Mitchell Thunderbird Sports Centre", "Vancouver",    "https://maps.app.goo.gl/qKD91YFLbUkc9V559", nullopt, { "Set A" } },
      { ME2026NA, 9814,  { PST,            local_days{2026y/4/20}  + 20h }, "WAMU Theater",                            "Seattle",      "https://maps.app.goo.gl/bym2QCvo9JBZgukw6", nullopt, { "Set B" } },
      { ME2026NA, 9815,  { PST,            local_days{2026y/4/22}  + 20h }, "San Jose Civic",                          "San Jose",     "https://maps.app.goo.gl/qPuR3TnKVfSKQbYt5", nullopt, { "Set C" } },
      { ME2026NA, 9815,  { PST,            local_days{2026y/4/23}  + 20h }, "San Jose Civic",                          "San Jose",     "https://maps.app.goo.gl/qPuR3TnKVfSKQbYt5", nullopt, { "Set A" } },
      { ME2026NA, 9816,  { PST,            local_days{2026y/4/25}  + 20h }, "Peacock Theater",                         "Los Angeles",  "https://maps.app.goo.gl/cNvgYsUXZKyD1psAA", nullopt, { "Set B" } },
      { ME2026NA, 9816,  { PST,            local_days{2026y/4/26}  + 20h }, "Peacock Theater",                         "Los Angeles",  "https://maps.app.goo.gl/cNvgYsUXZKyD1psAA", nullopt, { "Set C" } },
      { ME2026NA, 9817,  { PHOENIX_TZ,     local_days{2026y/4/28}  + 20h }, "Desert Diamond Arena",                    "Glendale",     "https://maps.app.goo.gl/4x3GqU7c84hNeb3G8", nullopt, { "Set A" } },
      { ME2026NA, 9818,  { CST,            local_days{2026y/4/30}  + 20h }, "Texas Trust CU Theatre",                  "Grand Prairie","https://maps.app.goo.gl/pDy6ARcbAMbh9VoN6", nullopt, { "Set B" } },
      { ME2026NA, 9819,  { CST,            local_days{2026y/5/1}   + 20h }, "H-E-B Center at Cedar Park",              "Cedar Park",   "https://maps.app.goo.gl/F2TqY3cRPpXs6vgL8", nullopt, { "Set C" } },
      { ME2026NA, 9820,  { EST,            local_days{2026y/5/3}   + 20h }, "Gas South Arena",                         "Duluth",       "https://maps.app.goo.gl/mpStYrFULStsCLZz8", nullopt, { "Set A" } },
      { ME2026NA, 9821,  { EST,            local_days{2026y/5/5}   + 20h }, "The Anthem",                              "Washington",   "https://maps.app.goo.gl/5GHNFc4djSfgey3J9", nullopt, { "Set B" } },
      { ME2026NA, 9822,  { EST,            local_days{2026y/5/7}   + 20h }, "Prudencial Center",                       "Newark",       "https://maps.app.goo.gl/krmFYX3bx3ETjWoF6", nullopt, { "Set C" } },
      { ME2026NA, 9823,  { EST,            local_days{2026y/5/10}  + 20h }, "Wang Theatre at the Boch Center",         "Boston",       "https://maps.app.goo.gl/dcsQsVz9ovb59vFUA", nullopt, { "Set A" } },
      { ME2026NA, 9823,  { EST,            local_days{2026y/5/11}  + 20h }, "Wang Theatre at the Boch Center",         "Boston",       "https://maps.app.goo.gl/dcsQsVz9ovb59vFUA", nullopt, { "Set B" } },
      { ME2026NA, 9824,  { TORONTO_TZ,     local_days{2026y/5/13}  + 20h }, "TD Coliseum",                             "Hamilton",     "https://maps.app.goo.gl/erep1AemU7w9LrqY9", nullopt, { "Set C" } },
      { ME2026NA, 9825,  { MEXICO_CITY_TZ, local_days{2026y/5/19}  + 20h }, "Pepsi Center WTC",                        "Mexico City",  "https://maps.app.goo.gl/HTv12b5NkAHucHz47", nullopt, { "Set A" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/24}  + 12h }, "ACT CITY Hamamatsu Main Hall",            "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Day", "Hamamatsu" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/24}  + 16h + 30min }, "ACT CITY Hamamatsu Main Hall",    "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Night", "Hamamatsu" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/25}  + 12h }, "ACT CITY Hamamatsu Main Hall",            "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Day", "Hamamatsu" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/25}  + 16h + 30min }, "ACT CITY Hamamatsu Main Hall",    "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Night", "Hamamatsu" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/26}  + 12h }, "ACT CITY Hamamatsu Main Hall",            "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Day", "Hamamatsu" } },
      { MM2026,   12249, { JST,            local_days{2026y/7/26}  + 16h + 30min }, "ACT CITY Hamamatsu Main Hall",    "Hamamatsu",    "https://maps.app.goo.gl/B4WdBR8UxaM82qNT8", nullopt, { "Night", "Hamamatsu" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/14}  + 12h }, "INTEX Osaka Hall 5A",                     "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Day", "Osaka" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/14}  + 16h + 30min }, "INTEX Osaka Hall 5A",             "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Night", "Osaka" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/15}  + 12h }, "INTEX Osaka Hall 5A",                     "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Day", "Osaka" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/15}  + 16h + 30min }, "INTEX Osaka Hall 5A",             "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Night", "Osaka" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/16}  + 12h }, "INTEX Osaka Hall 5A",                     "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Day", "Osaka" } },
      { MM2026,   12250, { JST,            local_days{2026y/8/16}  + 16h + 30min }, "INTEX Osaka Hall 5A",             "Osaka",        "https://maps.app.goo.gl/SAWVstxBHiy7yGNv6", nullopt, { "Night", "Osaka" } },
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/28}  + 12h }, "Makuhari Messe International Exhibition Hall 9",         "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/28}  + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Night", "Tokyo" } }),
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/29}  + 12h }, "Makuhari Messe International Exhibition Hall 9",         "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/29}  + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Night", "Tokyo" } }),
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/30}  + 12h }, "Makuhari Messe International Exhibition Hall 9",         "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Day", "Tokyo" } }),
      known_as("Tokyo", { MM2026,   12251, { JST,            local_days{2026y/8/30}  + 16h + 30min }, "Makuhari Messe International Exhibition Hall 9", "Chiba",        "https://maps.app.goo.gl/GYaL5bzGHLwL2xLt6", nullopt, { "Night", "Tokyo" } }),
      { MWY2026,  13120, { SHANGHAI_TZ,    local_days{2026y/10/31}  + 14h }, "Shanghai Jing'an Sports Center",          "Shanghai",     "https://maps.app.goo.gl/okQjZ99233fdEa8U8", nullopt, { "Day 1&Chengdu" } },
      { MWY2026,  13120, { SHANGHAI_TZ,    local_days{2026y/10/31}  + 19h }, "Shanghai Jing'an Sports Center",          "Shanghai",     "https://maps.app.goo.gl/okQjZ99233fdEa8U8", nullopt, { "Night 1" } },
      { MWY2026,  13120, { SHANGHAI_TZ,    local_days{2026y/11/1 }  + 14h }, "Shanghai Jing'an Sports Center",          "Shanghai",     "https://maps.app.goo.gl/okQjZ99233fdEa8U8", nullopt, { "Day 2" } },
      { MWY2026,  13120, { SHANGHAI_TZ,    local_days{2026y/11/1 }  + 19h }, "Shanghai Jing'an Sports Center",          "Shanghai",     "https://maps.app.goo.gl/okQjZ99233fdEa8U8", nullopt, { "Night 2" } },
      { MWY2026,  13120, { SHANGHAI_TZ,    local_days{2026y/12/26 } + 19h }, "Wuliangye Chengdu Performing Center",          "Chengdu",     "https://maps.app.goo.gl/PbcM16yjosfqfYZz8", nullopt, { "Day 1&Chengdu" } },
      { ME2026EU, 12222, { LONDON_TZ,      local_days{2026y/11/12} + 20h }, "The O2",                                  "London",       "https://maps.app.goo.gl/wc6fh8pVJogAUaWcA", nullopt, { "Set A" } },
      { ME2026EU, 12223, { BRUSSELS_TZ,    local_days{2026y/11/14} + 20h }, "ING Arena",                               "Brussels",     "https://maps.app.goo.gl/qXoKyoWRaDYGWhJ4A", nullopt, { "Set B" } },
      { ME2026EU, 12224, { AMSTERDAM_TZ,   local_days{2026y/11/15} + 20h }, "AFAS Live",                               "Amsterdam",    "https://maps.app.goo.gl/qNVDzeBM5vsT2rvj7", nullopt, { "Set A" } },
      { ME2026EU, 12225, { BERLIN_TZ,      local_days{2026y/11/17} + 20h }, "Velodrom",                                "Berlin",       "https://maps.app.goo.gl/JxVfuKYQ11xtSfec7", nullopt, { "Set B" } },
      { ME2026EU, 12226, { DUSSELDORF_TZ,  local_days{2026y/11/20} + 20h }, "PSD Bank Dome",                           "Düsseldorf",   "https://maps.app.goo.gl/goJ2uA8sYsw8HPas9", nullopt, { "Set A" } },
      { ME2026EU, 12227, { PARIS_TZ,       local_days{2026y/11/22} + 20h }, "Accor Arena",                             "Paris",        "https://maps.app.goo.gl/WnapRimvbmGaGFc57", nullopt, { "Set B" } },
      { ME2026EU, 12228, { MADRID_TZ,      local_days{2026y/11/24} + 20h }, "Palacio Vistalegre",                      "Madrid",       "https://maps.app.goo.gl/jBdeiWfbBmNx78R37", nullopt, { "Set A" } },
      { ME2026EU, 12228, { MADRID_TZ,      local_days{2026y/11/25} + 20h }, "Palacio Vistalegre",                      "Madrid",       "https://maps.app.goo.gl/jBdeiWfbBmNx78R37", nullopt, { "Set B" } },
      { ME2026EU, 12449, { LISBON_TZ,      local_days{2026y/11/27} + 20h }, "Sagres Campo Pequeno",                    "Lisbon",       "https://maps.app.goo.gl/geboSEGDRTy5TyrcA", nullopt, { "Set A" } },
      { SM2027,   13226, { JST,            local_days{2027y/2/5}   + 13h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
      { SM2027,   13226, { JST,            local_days{2027y/2/5}   + 17h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
      { SM2027,   13226, { JST,            local_days{2027y/2/6}   + 13h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
      { SM2027,   13226, { JST,            local_days{2027y/2/6}   + 17h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
      { SM2027,   13226, { JST,            local_days{2027y/2/7}   + 13h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
      { SM2027,   13226, { JST,            local_days{2027y/2/7}   + 17h }, "Zepp Sapporo",                            "Sapporo",      "https://maps.app.goo.gl/TFLmo89RNEkPkCeU8" },
    };
  }
} // namespace

const std::vector<live_event>& get_live_events()
{
    std::call_once(live_events_init_flag, init_live_events);
    return live_events_storage;
}

std::optional<std::chrono::sys_seconds> latest_show_start(ConcertTour tour)
{
    const auto& events = get_live_events();
    auto times = events
        | std::views::filter([tour](const auto& e) { return e.tour == tour; })
        | std::views::transform([](const auto& e) { return e.start_time.get_sys_time(); });
    if (std::ranges::empty(times)) return std::nullopt;
    return std::ranges::max(times);
}

/* live_events is grouped by tour, not sorted by time, so take the minimum. */
std::optional<live_event> next_live_event(std::chrono::sys_seconds now, std::optional<ConcertTour> tour)
{
    auto rng = get_live_events()
        | std::views::filter([now](const auto& e) { return now < e.start_time.get_sys_time(); })
        | std::views::filter([tour](const auto& e) { return !tour || *tour == e.tour; });
    auto it = std::ranges::min_element(rng, {}, [](const auto& e) { return e.start_time.get_sys_time(); });
    if (it == std::ranges::end(rng)) return std::nullopt;
    return *it;
}

bool
is_past_spoiler_window(const SetlistTrack& track)
{
    if (auto latest = latest_show_start(track.concert_short_name)) {
        constexpr auto show_duration = std::chrono::hours{3};
        return std::chrono::system_clock::now() > *latest + show_duration;
    }
    /* fallback for concerts without known show times */
    constexpr auto spoiler_duration = std::chrono::hours{36};
    auto concert = lookup_concert(track.concert_short_name);
    if (!concert) return true;
    return (std::chrono::system_clock::now() -
            static_cast<std::chrono::sys_days>(concert->last_date.value_or(concert->date)))
           > spoiler_duration;
}
