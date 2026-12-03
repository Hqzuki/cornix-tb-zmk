# 電源とスリープ

電源まわりは、センサー内部の省電力、ZMKのアイドルタイマー、XIAOのDeep Sleepの3つを分けて考えます。

## タイマー

| 時間 | 動作 |
| --- | --- |
| ボール操作が止まったとき | PAW3222がSleep1へ自動ダウンシフトし、センサー消費電力を下げる（Sleep2／3はXIAOのDeep Sleep中だけ） |
| 5分間操作がない | ZMKがアイドル状態になり、Deep Sleepへ移行する |
| 5分間操作がない | XIAO（Peripheral）がSystem OFF（Deep Sleep）へ入る |

ZMKのアイドル状態は内部の電源管理トリガーです。アイドル専用のLEDモードはありません。`CONFIG_ZMK_IDLE_TIMEOUT`と`CONFIG_ZMK_IDLE_SLEEP_TIMEOUT`はいずれも300000 msに設定されています。

## Deep Sleepからの復帰

- センサーのMOTION信号を起床入力として保持します。Deep Sleep中にボールを動かすとXIAOが再起動し、Cornix左手（Central）へ再接続します。
- キー入力ではXIAOは起きません。逆に、Cornix左右はDeep Sleepに入りません。
- 復帰には通常の起動・再接続時間がかかります。すぐ使える待機状態ではありません。
- センサー検出が終わっていない、またはMOTION信号が不安定な場合、XIAOがスリープを拒否して動作を続けることがあります。

## 無線設定

左手（Central・ホスト接続）は+8 dBm、右手は+2 dBm、XIAOは0 dBmです。右手（Peripheral）はLE 1M PHYに固定し、2M PHYを無効にしています。ホスト接続間隔は15 ms、分割接続は7.5 msです。右手はレイテンシ0（左手からのLED・接続先表示が即時に届く）、XIAOだけが接続後に自分でレイテンシ25を要求します（送るものがないときだけ最大約190 ms休む。ボールの送信は遅れない）。

Cornix左手はnRF52840の電源をDC-DC（REG1）で動かしています（XIAOは元からDC-DC）。右手はDC-DCにすると動かなくなったため（部品が載っていない）、LDOのままです。消費の大きいCentralを、DC-DCで動く左手にしています。電波の強さは変わらず、無線とCPUの電流が下がります。
