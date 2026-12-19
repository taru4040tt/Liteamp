# LiteAmp — 軽量ギターアンプシミュレーター (VST3 / AU / Standalone)

どのDAWでも使えるエフェクトプラグイン。CPU負荷を抑えるため、モノラル処理 + 2xオーバーサンプリング(IIRポリフェーズ)のみで構成。

## 信号経路
Input → Noise Gate → Tight HPF → [2x OS: Preamp(1〜3段, 非対称クリップ) → Bass/Mid/Treble → Presence → Power Amp(サグ+サチュレーション)] → Cabinet(内蔵 or IR) → Output

## パラメータ
Channel(Clean/Crunch/Lead), Input, Gate, Gain, Bass, Mid, Treble, Presence, Master(パワー段ドライブ), Output, Cabinet(Off/Built-in/IR)
IR は wav/aiff/flac を読み込み可能（プリセット保存時にパスも保存）。

## ビルド
必要: CMake 3.22+, C++17コンパイラ（Windows: Visual Studio 2022 / macOS: Xcode）。JUCE 8 は自動取得。

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel

成果物: build/LiteAmp_artefacts/Release/{VST3,AU,Standalone}
VST3は `-DLITEAMP_COPY_AFTER_BUILD=ON` でシステムのプラグインフォルダへ自動コピー。
（Windows: C:\Program Files\Common Files\VST3 / macOS: ~/Library/Audio/Plug-Ins/）

ローカルでビルドしたくない場合は、このフォルダをGitHubにpushすると
`.github/workflows/build.yml` が Windows/macOS 向けにビルドし、Artifactsからダウンロードできます。

## 使い方のコツ
- DIギターを入力。入力が小さい/大きい場合は Input で調整（目安: ピークが -12dBFS 前後）
- Lead で歪みすぎる時は Gain を下げ、Gate を -60dB 前後に
- 本格的な音作りは Cabinet を IR にして好みのキャビIRを読み込む
