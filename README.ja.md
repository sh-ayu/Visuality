# Visuality for LeviMC

[English](README.md)

![Visuality アイコン](assets/icon.png)

Java 版の人気パーティクル Mod [Visuality](https://modrinth.com/mod/visuality)（Alexey Belyaev 作 / MIT ライセンス）の、Minecraft 統合版（LeviLamina Client）向け忠実移植版です。

アメジストや鉱石・金/ダイヤ防具のきらめき、モブ攻撃時の骨・羽・エメラルド、スライムの飛沫、帯電クリーパーの電気火花、ソウルサンドの魂、雨天時の水面波紋など、原典の 8 種類のパーティクル演出をすべて追加します。

原典のドット絵テクスチャ（MIT ライセンス）を Mod 本体に内蔵しているため、リソースパックは不要です。完全にクライアント側のみで動作し、サーバーへパケットを一切送らないため、シングル・マルチどちらでもそのまま使えます。

## 対応環境と導入方法

Windows x64 版 Minecraft Bedrock **1.26.60.5** および **LeviLamina Client 26.60.\***（`26.60.10` SDK でビルド）向けです。

- **LeviLauncher：** 公開後は [Visuality をインストール](levilauncher://install/github.com/sh-ayu/Visuality?version=1.0.0) または LeviLauncher の Mod ブラウザから導入できます。
- **手動導入：** [Releases](https://github.com/sh-ayu/Visuality/releases) から `Visuality-client-windows-x64.zip` をダウンロードし、中の `Visuality` フォルダをインスタンスの `mods` フォルダへ展開してください。

## 収録エフェクト

| エフェクト | 発生条件 |
| --- | --- |
| アメジストのきらめき | アメジストの塊の周囲で光ります。 |
| 鉱石のきらめき | 金・ダイヤ・エメラルド鉱石（設定で追加可能）の露出した面から光ります。 |
| 防具のきらめき | 金・ダイヤ防具を装備したモブや三人称プレイヤーの周囲で光ります（一人称の自分では非表示）。 |
| 攻撃ヒット時のパーティクル | スケルトン系から骨、ウィザースケルトンから黒い骨、ニワトリから羽（気候バリアント対応）、村人からエメラルドが飛び散ります。 |
| スライムの飛沫 | スライムの着地時にサイズ別（小・中・大）の飛沫が出ます（色変更可能）。 |
| 帯電クリーパーの火花 | 帯電クリーパーの周囲に点滅する電気スパークが出ます。 |
| ソウルサンドの魂 | ソウルサンド／ソウルソイルの上や、その上をダッシュしたときに魂が浮かび上がります。 |
| 雨の波紋 | オーバーワールドで雨が降っているとき、満水の水面に波紋が広がります（バイオーム水色対応）。 |

## 設定

初回起動時に `mods/Visuality/config/config.json` が生成されます。変更は約 2 秒以内に再起動なしで自動反映されます。[ModMenuBE](https://github.com/AFAlimru/ModMenuBE) を導入していれば、ゲーム内から直接オン／オフや密度を調整できます。

（※[SubtleEffects](https://github.com/sh-ayu/SubtleEffects) と併用する場合は、重なる項目のみ好みでオフにして調整できます）

## ビルド方法

Windows x64・xmake 3.0 以上・Visual Studio Build Tools・`clang-cl` が必要です。

```bat
xmake f -m release --with_mod=y -y
xmake build visuality_tests
xmake run visuality_tests
xmake build Visuality
python scripts/package.py
```

## ライセンス・クレジット

- 原典 Java 版 [Visuality](https://github.com/PinkGoosik/visuality) およびパーティクルテクスチャ・アイコン：Copyright (c) 2021 Alexey Belyaev（[MIT License](LICENSE)）
- 統合版（LeviLamina）移植：Copyright (c) 2026 sh-ayu（[MIT License](LICENSE)）
- 依存ライブラリ等の著作権表示は [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) を参照してください。
