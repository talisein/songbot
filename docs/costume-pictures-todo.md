# Pictures of costumes to improve

Every costume has a picture, but these could be better. As of 28 December 2026. The rest of what there is to know about the
costumes is in [costumes.md](costumes.md).

## Too small

Mostly crops from photos of the stage.

| Costume | Name | Singer | Picture now | |
|---|---|---|---|---|
| `MIKU_LUCKY_ORB` | [Lucky☆Orb](https://www.youtube.com/watch?v=tsYOZj9qOHQ) | Miku | [260x420](../res/costume_pic_bd5c772a610a3592) | Good Smile made a figure of it, "UTA X KASOKU Ver." |
| `MIKU_PSI` | [Psi](https://www.youtube.com/watch?v=efXqozK4A40) | Miku | [240x340](../res/costume_pic_40462a2fd6872b34) |  |
| `MIKU_TELL_YOUR_WORLD` | [Tell Your World](https://www.fantasistautamaro.com/miku1/) | Miku | [220x360](../res/costume_pic_52d64be4c8fb11ae) | Good, but small. The artwork of the EP is on Fantasista Utamaro's page, the poster at 849x1200 |
| `MIKU_NATSUKAZE` | [Natsukaze](https://project-diva.fandom.com/wiki/Natsukaze) | Miku | [280x420](../res/costume_pic_de76919bbb363f2c) |  |
| `RIN_8HIT` | [8HIT](https://www.youtube.com/watch?v=UDskSD_F9KA) | Rin | [130x210](../res/costume_pic_e2b0ab8db92c18a0) |  |
| `LEN_8HIT` | [8HIT](https://www.youtube.com/watch?v=UDskSD_F9KA) | Len | [130x210](../res/costume_pic_64117704a08da552) |  |
| `RIN_BAD_SHARK` | [Bad Shark](https://www.youtube.com/watch?v=4FV-sT2_WB4) | Rin | [270x340](../res/costume_pic_ac485992dd4e2353) | The costume is after the illustration of the music video |
| `RIN_TENGAKU` | [Tengaku -Soukyou-](https://www.youtube.com/watch?v=nnsd2dNk9nQ) | Rin | [150x250](../res/costume_pic_048da0a206ccff5f) | The same |
| `LEN_TENGAKU` | [Tengaku -Soukyou-](https://www.youtube.com/watch?v=nnsd2dNk9nQ) | Len | [150x250](../res/costume_pic_36456a1bbd3d9566) | The same |
| `LEN_FLYWAY` | [Flyway](https://vocaloid.fandom.com/wiki/Hatsune_Miku_Magical_Mirai_2025) | Len | [150x390](../res/costume_pic_f5f021b6db4256f4) |  |
| `KAITO_FLYWAY` | [Flyway](https://vocaloid.fandom.com/wiki/Hatsune_Miku_Magical_Mirai_2025) | KAITO | [150x410](../res/costume_pic_6cff6cf04d40d81c) |  |
| `MEIKO_SILHOUETTE` | [Silhouette Dancing in the Night](https://www.youtube.com/watch?v=ho9VLf-V1rA) | MEIKO | [240x310](../res/costume_pic_8d7090e75ddc5f7f) |  |

## Hard to make out

| Costume | Name | Singer | Picture now | |
|---|---|---|---|---|
| `MIKU_NICOLAS_BUFFE` | [Nicolas Buffe](https://blog.piapro.net/2018/10/fm1810291-1.html) | Miku | [300x424](../res/costume_pic_ab063400f05c0973) | Miku is tiny in the artwork. The [report](https://blog.piapro.net/2018/12/n181219-1.html) has a photo of the stage, N181219_13.jpg, where she is a little bigger |
| `MIKU_KIMAGURE_MERCY` | [Kimagure Mercy](https://www.youtube.com/watch?v=o1iz4L-5zkQ) | Miku | [500x750](../res/costume_pic_2f87fa0d992470ad) | Dark. There is a Nendoroid of it |
| `MIKU_MY_STAGE_WITH_YOU` | [My Stage With You](https://www.youtube.com/watch?v=OBhRRKbTD_w) | Miku | [1146x716](../res/costume_pic_fc7d581414a8a8c9) | Only the upper half. The design by 梨伊荼 won a contest, so there should be a sheet |
| `MIKU_EXPO_2020_USA_CANADA` | [Miku Expo 2020 USA & Canada](https://vocaloid.fandom.com/wiki/HATSUNE_MIKU_EXPO_2020_USA_%26_CANADA) | Miku | [500x750](../res/costume_pic_6a7ea031022d79b6) | Clear, but with blurred glowsticks at the edges |

## Good design sheets in a low resolution

| Costume | Name | Singer | Picture now | |
|---|---|---|---|---|
| `MIKU_MAGICAL_MIRAI_2018` | [Magical Mirai 2018](https://vocaloid.fandom.com/wiki/Hatsune_Miku_Magical_Mirai_2018) | Miku | [500x353](../res/costume_pic_62613da90084c943) |  |

## Where to look

- [Crypton's blog](https://blog.piapro.net/): not only the reports of the concerts, but also the posts about goods, figures and
  announcements, which had the best pictures of the Kodo costumes. In the reports the text is sometimes below its photo.
- The [Vocaloid Wiki](https://vocaloid.fandom.com/) has photos of many songs. They can be cropped by their URL, see `window-crop` in
  `src/costumes-table.cpp`.
- The site of each Magical Mirai, such as [2023's](https://magicalmirai.com/2023/special_gallery.html), has the design sheets in its
  gallery. They are backgrounds, so the URL is in the CSS. 2018's has no such page.
- The posts of the artists, for the contests.

## How to replace one

- **It is online:** put its URL in `src/costumes-table.cpp` and push, or run `vocadb-scraper costumes`.
- **It is a file:** put `file:` and a new name there, such as `file:psi_design_sheet`, and run `vocadb-scraper costumes`. It says what
  to call the file in `res/`. Run it again when it is there. A later picture needs another name, or browsers keep the old one.

If the picture is wide, its card shows only a part of it. Which part is in the website's `assets/js/module-crops.js`, by the name of the
file, so a new picture needs a new line there and the old one can go.

Look at the result on the modules page with `script/serve-local` in the website's repository.
