# Costumes at the concerts

What the singers wore for which song, in [`costumes.tsv`](costumes.tsv). Collected on 28 December 2026. The bot has all
that are known: `src/costumes-table.cpp` is the list, with pictures, and the setlists say who wore what with
`.wearing({...})`. No command shows them yet, but [mikutime.link/modules/](https://mikutime.link/modules/) does, from the
`costumes.json` and the pictures that `songbot-export-json` writes.

## Where it is from

- **The [初音ミク Wiki](https://w.atwiki.jp/hmiku/pages/72881.html)** (atwiki, Japanese, by fans) is the source of all of
  it. The page of each concert has a column モジュ or モデル in its setlist: 既存 is a module from the Project DIVA or
  Project mirai games, 専用 a costume made for the concerts, and an empty cell the default costume. Below the setlist it names the modules,
  and says what some of the made ones are.
- **The English names** are the titles of the modules' pages on the
  [Project DIVA Wiki](https://project-diva.fandom.com/wiki/Category:Modules). The games may write some of them differently.
  A singer's name in front is left out: "Hatsune Miku Cute" is "Cute", and Miku's and Rin's are told apart by singer.
- **The Project DIVA Wiki** also lists the modules worn at four concerts: 39's Giving Day 2010 and 2012, Mikunopolis and Magical
  Mirai 2013. All 42 songs that both have agree, and it named four costumes that the 初音ミク Wiki only marks.
- **マジカルミライ全曲一覧**, the spreadsheet, says nothing about costumes.
- Vocawiki has remarks on some songs, such as "in the Crypton 19 model", on its page of Miku With You 2024. That is about versions of the
  default models, which the 初音ミク Wiki doesn't tell apart. Not collected.

- **The costumes made for the concerts** have no names of their own. In the bot a key visual is called after its concert, and a
  music video's or a contest's after its song. Their pictures are, where there is one, the concept art on
  [Crypton's blog](https://blog.piapro.net/), the [Vocaloid Wiki](https://vocaloid.fandom.com/) or the
  [Snow Miku site](https://snowmiku.com/about.html), and otherwise the visual or a photo of the stage. Each was looked at.
  A stage photo on the Vocaloid Wiki is cropped by its URL (`window-crop`). A `file:` picture was supplied by you: that of
  "M@GICAL☆CURE!" is the winning design by NICOYUKA and なるしま, from
  [its tweet](https://x.com/maya_zbrs/status/1713069381507600599), and that of "Thousand Little Voices" the one by Aizumarill, from
  [its tweet](https://x.com/Aizumarill/status/1336324253440901120).

## The file

One line for each song and concert that wasn't in the default costume: 769 lines for 72 tours.

| Column | |
|---|---|
| `tour` | Our `ConcertTour` |
| `song` | The name in our song table. `(MC 1)` is talk, `(all)` the whole concert |
| `kind` | `module` from a game, or `live`, made for the concerts |
| `costume` | English name, with the singer if it isn't in the name. For `live`, what it was made after. Empty if the wiki doesn't say |
| `note` | |
| `song_ja`, `costume_ja` | As the wiki writes them, with its typos |
| `source` | The page of the concert |

| | Costume known | Not known |
|---|---|---|
| `module` | 444 | 17 |
| `live` | 75 | 233 |

## What to be careful about

- **A song that isn't there** was in the default costume, by the wiki. That isn't always right: "Unknown Mother-Goose" at Miku Expo
  2024 North America was in the costume that it has at Coachella, by you. It has been played with a special
  guitar only a few times, and not always the same one, so its other blanks are left as they are. Which version of the default models isn't recorded.
- **Which shows** isn't in the file. If a song was played only at some, that is in our setlists.
- `live` without a costume often is one that was first described at an earlier concert. The wiki repeats only that it was
  made for the concerts, so it wasn't filled in.
- **Pokémon VOLTAGE Live**: the 初音ミク Wiki says that the key visual's costume was worn in every song with characters, but
  the photos on the Vocaloid Wiki show it only in "Volt Tackle", "JUVENILE", "Spiral Melodies", "Electricity Forecast",
  "After Epochs" and, in its white version, "Crossroad". The bot has those six. A photo shows only one moment of a song.
- **"Intergalactic Bound" at the three Miku Expo 2024 tours** was in the costume of Miku Expo's 10th anniversary, by you and a photo of
  the New Zealand & Australia tour on Crypton's blog. The wiki says "the main visual", which isn't that of the tours.
- **"Because You're Here" at Magical Mirai 2020**: the wiki says only "the main visual", of which there were two, Summer Festival for
  Osaka and Winter Festival for Tokyo. The bot has both; which was worn where is not confirmed.
- **"Tell Your World"** has the costume of the EP's cover, by Fantasista Utamaro and mebae. Its picture is from Magical Mirai 2018.
- **Snow Miku** 2011 to 2013, 2021, 2022 and 2024 to 2027 are in the bot's list ahead of use: no setlist has them so far.
- For a duet, the wiki sometimes names one singer's module only.
- Missing: Miku FES'09, whose page has no setlist table; Lady Gaga's artRAVE and DecoMiku Live, which weren't looked at; and Snow Miku 2027,
  whose page only lists past theme songs.
- Magical Mirai's 10th Anniversary is one page for `MM2022` and `MM10Sapporo`. Its songs are listed for each that played them.
- The page of Miku Expo 2016 China names a module for "Weekender Girl", which isn't in its setlist or ours. Left out.
- Songs with a note that starts with "not in our setlist" are mistakes of the wiki. They are in [setlist-conflicts.md](setlist-conflicts.md), "The 初音ミク Wiki has other songs".

## The modules

"First in" is what the wiki gives as the first game: F is the PlayStation 3 version, f the Vita's. "Uses" counts songs and
talks at all tours.

| English | Japanese | Singer | First in | Uses |
|---|---|---|---|---|
| [Agitation](https://project-diva.fandom.com/wiki/Agitation) | アジテーション | Miku | F, f | 12 |
| [Ambivalence](https://project-diva.fandom.com/wiki/Ambivalence) | アンビヴァレンツ | Miku | X | 5 |
| [Americana](https://project-diva.fandom.com/wiki/Americana) | AMERICANA | Miku | Arcade | 1 |
| [Angel](https://project-diva.fandom.com/wiki/Angel) | エンジェル | Miku | 2nd | 1 |
| [ARIFURE Miku](https://project-diva.fandom.com/wiki/ARIFURE_Miku) | ありふれミク | Miku | mirai 2 | 6 |
| [Avant-garde](https://project-diva.fandom.com/wiki/Avant-garde) | アバンガード | Miku | F 2nd | 5 |
| [Brilliant Butterfly](https://project-diva.fandom.com/wiki/Brilliant_Butterfly) | ブリリアント・バタフライ | Miku | X | 3 |
| [Celebration](https://project-diva.fandom.com/wiki/Celebration) | セレブレーション | Miku |  | 1 |
| [Colorful Gumdrop](https://project-diva.fandom.com/wiki/Colorful_Gumdrop) | カラフルドロップ | Miku | 2nd | 9 |
| [Conflicted](https://project-diva.fandom.com/wiki/Conflicted) | コンフリクト | Miku | Extend | 15 |
| [DE:MONSTAR](https://project-diva.fandom.com/wiki/DE:MONSTAR) | DE:MONSTAR | Miku | X | 13 |
| [Deep Sea Girl](https://project-diva.fandom.com/wiki/Deep_Sea_Girl_(Module)) | 深海少女 | Miku | mirai | 14 |
| [Dimensional](https://project-diva.fandom.com/wiki/Dimensional) | ディメンション | Miku | F 2nd | 8 |
| [Gothic](https://project-diva.fandom.com/wiki/Gothic) | ゴシック | Miku | DIVA | 1 |
| [Append](https://project-diva.fandom.com/wiki/Hatsune_Miku_Append) | 初音ミク アペンド | Miku | 2nd | 2 |
| [Butterfly](https://project-diva.fandom.com/wiki/Hatsune_Miku_Butterfly) | 初音ミク 蝶 | Miku | 2nd | 7 |
| [Cute](https://project-diva.fandom.com/wiki/Hatsune_Miku_Cute) | 初音ミク キュート | Miku | 2nd | 1 |
| [Swimwear](https://project-diva.fandom.com/wiki/Hatsune_Miku_Swimwear) | 初音ミク スイムウェア | Miku | DIVA | 1 |
| [Heart Hunter](https://project-diva.fandom.com/wiki/Heart_Hunter) | ハートハンター | Miku | DIVA | 1 |
| [High Fever](https://project-diva.fandom.com/wiki/High_Fever) | はいふぃいばぁ | Miku | X | 4 |
| [Honey Whip](https://project-diva.fandom.com/wiki/Honey_Whip) | ハニーウィップ | Miku | F | 7 |
| [Infinity](https://project-diva.fandom.com/wiki/Infinity) | ∞ | Miku | 2nd | 19 |
| [Jersey](https://project-diva.fandom.com/wiki/Jersey) | ジャー★ジ | Miku | 2nd | 1 |
| [Kitty Cat](https://project-diva.fandom.com/wiki/Kitty_Cat) | にゃんこ | Miku | DIVA | 1 |
| [Little Red](https://project-diva.fandom.com/wiki/Little_Red) | みくずきん | Miku | 2nd | 2 |
| [Magical Mirai](https://project-diva.fandom.com/wiki/Magical_Mirai) | マジカルミライ | Miku | F 2nd | 5 |
| [Magician](https://project-diva.fandom.com/wiki/Magician) | マジシャン | Miku | DIVA | 1 |
| [Meteorite](https://project-diva.fandom.com/wiki/Meteorite) | メテオライト | Miku | F 2nd | 1 |
| [Natsukaze](https://project-diva.fandom.com/wiki/Natsukaze) | なつかぜ | Miku | Music Girl | 1 |
| [Natural](https://project-diva.fandom.com/wiki/Natural) | ナチュラル | Miku | DIVA | 5 |
| [Pansy](https://project-diva.fandom.com/wiki/Pansy) | パンジー | Miku | f | 9 |
| [Pierretta](https://project-diva.fandom.com/wiki/Pierretta) | ピエレッタ | Miku | f | 6 |
| [Pirate](https://project-diva.fandom.com/wiki/Pirate) | パイレーツ | Miku | DIVA | 1 |
| [Pizzicato](https://project-diva.fandom.com/wiki/Pizzicato) | ピチカート | Miku | X | 7 |
| [Plug-In](https://project-diva.fandom.com/wiki/Plug-In) | プラグイン | Miku | DIVA | 1 |
| [Powder](https://project-diva.fandom.com/wiki/Powder) | パウダー | Miku | 2nd | 4 |
| [Princess Blanche](https://project-diva.fandom.com/wiki/Princess_Blanche) | プランセス・ブランシュ | Miku | mirai 2 | 2 |
| [Punk](https://project-diva.fandom.com/wiki/Punk) | パンク | Miku | DIVA | 2 |
| [Raspberryism](https://project-diva.fandom.com/wiki/Raspberryism) | ラズベリーイズム | Miku | X | 8 |
| [Regret](https://project-diva.fandom.com/wiki/Regret) | リグレット | Miku | F 2nd | 6 |
| [Ribbon Girl](https://project-diva.fandom.com/wiki/Ribbon_Girl) | リボンガール | Miku | F | 6 |
| [Rockin' Stone](https://project-diva.fandom.com/wiki/Rockin%27_Stone) | ロッキンストーン | Miku | X | 6 |
| [Saihate Miku](https://project-diva.fandom.com/wiki/Saihate_Miku) | サイハテミク | Miku | 2nd | 4 |
| [Silent Voice](https://project-diva.fandom.com/wiki/Silent_Voice) | サイレントボイス | Miku | X | 2 |
| [Siren](https://project-diva.fandom.com/wiki/Siren) | サイレン | Miku | F 2nd | 1 |
| [Snow Miku 2010](https://project-diva.fandom.com/wiki/Snow_Miku_2010) | 雪ミク 2010 | Miku | 2nd | 5 |
| [Snow Miku 2014](https://project-diva.fandom.com/wiki/Snow_Miku_2014) | 雪ミク 2014 | Miku | Arcade Future Tone | 4 |
| [Snow Miku 2015](https://project-diva.fandom.com/wiki/Snow_Miku_2015) | 雪ミク 2015 | Miku | Arcade Future Tone | 4 |
| [Snow Miku 2016](https://project-diva.fandom.com/wiki/Snow_Miku_2016) | 雪ミク 2016 | Miku | Arcade Future Tone | 1 |
| [Snow Miku 2017](https://project-diva.fandom.com/wiki/Snow_Miku_2017) | 雪ミク 2017 | Miku | Arcade Future Tone | 1 |
| [Snow Miku 2018](https://project-diva.fandom.com/wiki/Snow_Miku_2018) | 雪ミク 2018 | Miku | Future Tone DX | 3 |
| [Snow Miku 2019](https://project-diva.fandom.com/wiki/Snow_Miku_2019) | 雪ミク 2019 | Miku | Future Tone DX | 4 |
| [Spiritual](https://project-diva.fandom.com/wiki/Spiritual) | スピリチュアル | Miku | 2nd | 1 |
| [Star Vocalist](https://project-diva.fandom.com/wiki/Star_Vocalist) | スターヴォイス | Miku | f | 4 |
| [Supreme](https://project-diva.fandom.com/wiki/Supreme) | シュプリーム | Miku | F 2nd | 17 |
| [Twinkle Star](https://project-diva.fandom.com/wiki/Twinkle_Star) | トゥインクルスター | Miku | X | 6 |
| [Ultimate](https://project-diva.fandom.com/wiki/Ultimate_Miku) | アルティメット・ミク | Miku | X | 1 |
| [Vintage Dress](https://project-diva.fandom.com/wiki/Vintage_Dress) | ヴィンテージドレス | Miku | 2nd | 3 |
| [White Dress](https://project-diva.fandom.com/wiki/White_Dress) | ホワイトドレス | Miku | DIVA | 2 |
| [White Gown](https://project-diva.fandom.com/wiki/White_Gown) | ホワイトワンピース | Miku | 2nd | 1 |
| [Yellow](https://project-diva.fandom.com/wiki/Yellow_(Module)) | イエロー | Miku | 2nd | 13 |
| [Black Star](https://project-diva.fandom.com/wiki/Black_Star) | ブラックスター | Rin | Extend | 3 |
| [Burning Stone](https://project-diva.fandom.com/wiki/Burning_Stone) | バーニングストーン | Rin | X | 21 |
| [Cheerful Candy](https://project-diva.fandom.com/wiki/Cheerful_Candy) | チアフルキャンディ | Rin | 2nd | 9 |
| [Cute](https://project-diva.fandom.com/wiki/Kagamine_Rin_Cute) | 鏡音リン キュート | Rin | 2nd | 1 |
| [Lyrical Star](https://project-diva.fandom.com/wiki/Lyrical_Star) | リリカルスター | Rin | X | 6 |
| [Magic Chef](https://project-diva.fandom.com/wiki/Magic_Chef) | マジックシェフ | Rin | mirai 2 | 9 |
| [Pâtissier Gretel](https://project-diva.fandom.com/wiki/P%C3%A2tissier_Gretel) | パティシエグレーテル | Rin | X | 6 |
| [Reactor](https://project-diva.fandom.com/wiki/Reactor) | リアクター | Rin | 2nd | 9 |
| [Scissors](https://project-diva.fandom.com/wiki/Scissors) | シザーズ | Rin | F | 11 |
| [Ultimate](https://project-diva.fandom.com/wiki/Ultimate_Rin) | アルティメット・リン | Rin | X | 4 |
| [Blue Moon](https://project-diva.fandom.com/wiki/Blue_Moon) | ブルームーン | Len | Extend | 1 |
| [Lightning Stone](https://project-diva.fandom.com/wiki/Lightning_Stone) | ライトニングストーン | Len | X | 15 |
| [Pâtissier Hansel](https://project-diva.fandom.com/wiki/P%C3%A2tissier_Hansel) | パティシエヘンゼル | Len | X | 6 |
| [Ultimate](https://project-diva.fandom.com/wiki/Ultimate_Len) | アルティメット・レン | Len | X | 4 |
| [White Edge](https://project-diva.fandom.com/wiki/White_Edge) | ホワイトエッジ | Len | F 2nd | 2 |
| [Amour](https://project-diva.fandom.com/wiki/Amour) | アムール | Luka | f | 3 |
| [Fresh Star](https://project-diva.fandom.com/wiki/Fresh_Star) | フレッシュスター | Luka | X | 6 |
| [Hard Rock](https://project-diva.fandom.com/wiki/Hard_Rock) | ハードロック | Luka | Extend | 6 |
| [Izayoi](https://project-diva.fandom.com/wiki/Izayoi) | 十六夜 | Luka | X | 1 |
| [Blossom](https://project-diva.fandom.com/wiki/Megurine_Luka_Blossom) | 巡音ルカ 華 | Luka | 2nd | 7 |
| [Conflict](https://project-diva.fandom.com/wiki/Megurine_Luka_Conflict) | 巡音ルカ コンフリクト | Luka | Arcade | 15 |
| [V4X](https://project-diva.fandom.com/wiki/Megurine_Luka_V4X) | 巡音ルカ V4X | Luka | Arcade | 21 |
| [Successor](https://project-diva.fandom.com/wiki/Successor) | サクセサー | Luka | F 2nd | 5 |
| [Blue Crystal](https://project-diva.fandom.com/wiki/Blue_Crystal) | ブルークリスタル | MEIKO | f | 5 |
| [Lorelei](https://project-diva.fandom.com/wiki/Lorelei) | ローレライ | MEIKO | Extend | 7 |
| [V3](https://project-diva.fandom.com/wiki/MEIKO_V3) | MEIKO V3 | MEIKO | Future Tone | 4 |
| [Passion Star](https://project-diva.fandom.com/wiki/Passion_Star) | パッションスター | MEIKO | X | 6 |
| [Scarlet](https://project-diva.fandom.com/wiki/Scarlet) | スカーレット | MEIKO | 2nd | 15 |
| [Strawberry Witch](https://project-diva.fandom.com/wiki/Strawberry_Witch) | ストロベリーウィッチ | MEIKO | X | 6 |
| [Ultimate](https://project-diva.fandom.com/wiki/Ultimate_MEIKO) | アルティメット・MEIKO | MEIKO | X | 4 |
| [Guilty](https://project-diva.fandom.com/wiki/Guilty) | ギルティ | KAITO | f | 3 |
| [V3](https://project-diva.fandom.com/wiki/KAITO_V3) | KAITO V3 | KAITO | Arcade | 1 |
| [Mysterious Butterfly](https://project-diva.fandom.com/wiki/Mysterious_Butterfly) | ミステリアス・バタフライ | KAITO | X | 7 |
| [Prince Blanc](https://project-diva.fandom.com/wiki/Prince_Blanc) | プランス・ブラン | KAITO | mirai 2 | 2 |
| [Requiem](https://project-diva.fandom.com/wiki/Requiem) | レクイエム | KAITO | f | 13 |
| [School Uniform★Parka](https://project-diva.fandom.com/wiki/School_Uniform%E2%98%85Parka) | 学ラン★パーカー | KAITO | F | 6 |
