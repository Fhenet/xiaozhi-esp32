# ZERO custom expression assets

The ZERO build selects the checked-in `zero-assets.bin.gz.b64` package through
`sdkconfig_append` in this board's `config.json`. The build decodes the
gzip/base64 wrapper and uses Xiaozhi's normal custom-assets pipeline, which
rebuilds speech models for the active sdkconfig before flashing the assets
partition. Do not flash this package at a hard-coded offset; use the generated
merged firmware or the partition-aware flash target.

The package contains these GIF expression names:

| Xiaozhi expression | GIF file |
| --- | --- |
| `neutral` | `emoji_c523ba12.gif` |
| `sleepy` | `emoji_baddaa87.gif` |
| `loving` | `emoji_673dd94b.gif` |
| `angry` | `emoji_7e071f6c.gif` |

The custom sleeping GIF is the 45-frame `emoji_baddaa87.gif`. Keep the GIFs
as GIFs; Xiaozhi's expression renderer owns screen animation. The ZERO status
LED remains a separate emotion indicator.
