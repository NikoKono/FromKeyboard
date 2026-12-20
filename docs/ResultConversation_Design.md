# リザルト後の会話シーン 設計案（第 2 版）

> 更新日：2026-11-02　状態：設計の見直し中／実装前
> 第 1 版からの主な変更：会話シーンの流れ（トランジション・選択肢の繰り返し）を追加し、
> プロローグと会話シーンで共通の処理を「会話の部品」として切り出して、場面に依存しない名前に変更した

---

## 1. 目的

ステージをクリアしたあとに、キャラクター（コア・プレイヤー）の会話を挟む。
参考：OMORI・ドラゴンクエスト・Undertale の会話シーン

- キャラクターの個性と関係性を少しずつ見せる
- クリアの結果（ステージ・初クリアか・やり直した回数）に反応させる
- プロローグで作った感情の演出を、物語の中で使い続ける

---

## 2. 会話シーンの流れ

### 2-1. 流れ（仕様）

| # | 場面 | 画面に出ているもの | 操作 |
|---|---|---|---|
| 1 | リザルト画面で項目を選ぶ | リザルト画面 | Enter |
| 2 | **リザルトの終了トランジション** | リザルト画面が暗くなっていく | なし |
| 3 | **会話の開始トランジション** | 背景とキャラクターはすでに表示（暗い状態から明るくなる） | なし |
| 4 | トランジション後 | メッセージウィンドウ・話者アイコン・テキストを表示 | — |
| 5 | セリフの表示 | セリフの感情に合わせて、キャラクターの表情・エフェクトが変わる | **Enter でセリフを進める** |
| 6 | 選択肢 | 選択肢の一覧とカーソル | **上下キーで選ぶ／Enter で決定** |
| 7 | 分岐 | 選んだ結果に合わせたセリフ | Enter |
| 8 | 同じ選択肢の繰り返し（ある場合） | 特別なセリフのあと、元のセリフと同じ選択肢をもう一度出す | 上下キー・Enter |
| 9 | **会話の終了トランジション** | 画面が暗くなっていく | なし |
| 10 | セレクトシーンに戻る | セレクト画面 | — |

### 2-2. 状態の移り変わり

会話の再生は、次の状態を順番に移り変わる。どの状態で何をするかを 1 か所（`C_ConversationPlayer`）で管理する。

```
 [TransitionIn]  開始トランジション中（背景・キャラクターのみ表示。ウィンドウは出さない）
       │ 明るくなりきったら
       ▼
 [Typing] ◀──────────────────────────────┐  1 文字ずつ表示（Enter で全文表示）
       │ 全文表示したら                    │
       ▼                                  │
 [WaitAdvance]  ▼ を表示して Enter を待つ  │
       │ Enter                            │
       ▼                                  │
  次の命令を読む ──セリフ──────────────────┘
       │
       ├─ @choice ──▶ [Choosing]  上下キーで選ぶ／Enter で決定 ─▶ 選んだラベルへ飛ぶ ─▶ 次の命令を読む
       │
       └─ @end ────▶ [TransitionOut]  終了トランジション中
                          │ 暗くなりきったら
                          ▼
                     [Finished]  シーン側が次のシーン（セレクト）へ切り替える
```

---

## 3. プロローグと会話シーンで共通の処理

### 3-1. 共通の処理と、そうでない処理

| 処理 | プロローグ | 会話シーン | 扱い |
|---|---|---|---|
| 台本（セリフのファイル）の読み込み | ○ | ○ | **共通** |
| Enter でセリフを進める | ○ | ○ | **共通** |
| タイプライター表示・会話音 | ○ | ○ | **共通** |
| 感情の計算（割合で混ぜる・曲線・余韻） | ○ | ○ | **共通** |
| 表情（話者アイコン）・感情エフェクト・カメラのぶれ | ○ | ○ | **共通** |
| 文字全体と一部分の色・動き・大きさ | ○ | ○ | **共通** |
| 声の速さ・キャラクターのアニメーション | ○ | ○ | **共通** |
| 選択肢（上下・決定）・分岐 | （今は無い） | ○ | **共通**（新規。プロローグでも使えるようになる） |
| トランジション | （今は無い） | ○ | **共通**（新規。どのシーンでも使える） |
| デバッグ画面（感情・曲線・エフェクト・範囲の編集） | ○ | ○ | **共通**（どちらのシーンでも同じ画面で調整できる） |
| どの台本を流すか | プロローグの台本 | クリア結果に合った台本 | 場面ごと |
| 会話が終わったあとの行き先 | セレクト | セレクト | 場面ごと |
| 背景 | プロローグの背景 | 会話シーンの背景 | 場面ごと |

### 3-2. 共通の部品と、新しい名前

今は共通の処理がほとんど `C_PrologueScene` の中にあり、名前も「プロローグ」に寄っている。
これを、場面に依存しない名前の部品に分ける。

| 新しい部品 | 役割 | 今の場所（C_PrologueScene の中など） |
|---|---|---|
| **`C_DialogueScript`**（台本） | 台本の読み込み・保存、命令（分岐・選択肢・条件）の解釈 | `LoadDialogueFromFile` / `SaveDialogueToFile` / 範囲の装飾タグの読み書き（static 関数） |
| **`C_TypewriterText`**（文字送り） | 1 文字ずつ表示する、全文表示に飛ばす、文字数に合わせて会話音を鳴らす | `UpdateTypewriter` / `FinishTypewriter` / `typewriter〇〇` / `talkSe〇〇` |
| **`C_EmotionDirector`**（感情の演出） | 感情の計算（割合・曲線・余韻）と、表情・感情エフェクト・カメラ・文字の色と動き・声・アニメーションへの反映 | `ApplyLineEmotion` / `ApplyVoiceAndAnimation` / `BuildRichLines` / `UpdateSpeakerFace` / `UpdateEmotionEffect` / `UpdateCameraShake` / `ComputeEffectiveMix` / `MakeEffectiveLine` |
| **`C_SpeakerFaceSet`**（表情の一覧） | 話者ごとの表情テクスチャと、気分 → 表情の対応 | `InitMoodFaces` / `SelectMoodFace` / `UninitMoodFaces` / `m_coreMoodFaces` |
| **`C_ChoiceMenu`**（選択肢）新規 | 選択肢の表示、上下キーでの選択、Enter での決定 | — |
| **`C_ScreenTransition`**（トランジション）新規 | 画面を暗くする・明るくする（どのシーンでも使う） | — |
| **`C_ConversationPlayer`**（会話の再生） | 上の部品をまとめて動かす。2-2 の状態の移り変わりと、Enter・上下キーの入力 | `ShowCurrentLine` / `Update` の中の Enter の処理 |
| **`C_ConversationDebugUI`**（会話のデバッグ画面） | 感情・曲線・余韻・エフェクト・カメラ・声とアニメーション・範囲の編集の ImGui | `DrawEmotionPersonalityWindow` と各 `Draw〇〇Section` / `DrawRangeEditSection` / なぞって選ぶ処理 |

### 3-3. 名前の変更（今の名前 → 新しい名前）

「プロローグ」「個性（Personality）」「テスト」など、今の役割と合わない名前を直す。

| 今の名前 | 新しい名前 | 理由 |
|---|---|---|
| `C_PrologueScene::ShowCurrentLine` | `C_ConversationPlayer::ShowLine` | 会話シーンでも使う |
| `C_PrologueScene::UpdateTypewriter` / `FinishTypewriter` | `C_TypewriterText::Update` / `Skip` | 文字送りを部品にする |
| Enter で次へ進む処理（`Update` の中） | `C_ConversationPlayer::Advance` | 「ボタンでセリフを送る」を 1 つの関数にする |
| `C_PrologueScene::ApplyLineEmotion` | `C_EmotionDirector::ApplyTextEmotion` | 感情の演出を部品にする |
| `C_PrologueScene::UpdateSpeakerFace` | `C_EmotionDirector::UpdateFace` | 同上 |
| `C_PrologueScene::UpdateEmotionEffect` | `C_EmotionDirector::UpdateEffect` | 同上 |
| `C_PrologueScene::UpdateCameraShake` | `C_EmotionDirector::UpdateCamera` | 同上 |
| `C_PrologueScene::MakeEffectiveLine` | `C_EmotionDirector::MakeEffectiveLine` | 余韻の計算も演出側に置く |
| `C_PrologueScene::GetSpeakerName` | `C_DialogueLine::SpeakerName` | セリフ自身が持つ情報 |
| `C_EmotionPersonality`（クラス）／`personality`（変数） | `C_EmotionCurveSet`／`emotionCurves` | 「個性の曲線」は廃止済み。今は感情ごとの曲線の集まり |
| `DrawEmotionPersonalityWindow` | `C_ConversationDebugUI::DrawEmotionWindow` | 個性の曲線は廃止済み |
| `DrawPersonalityCurveSection` | `DrawEmotionCurveSection` | 同上 |
| `testSpeaker`（`C_Speaker`） | `character` | テスト用ではなく、正式なキャラクター |
| `C_DialogueLine`（`C_PrologueScene.h` の中） | `C_DialogueLine`（`C_DialogueScript.h` へ移す） | 名前はそのまま、置き場所を共通にする |

※ 保存ファイル（`save/emotion_curves.txt` など）の名前と中身は変えない。どちらのシーンも同じ設定を読む。

### 3-4. 部品のつながり

```
 C_PrologueScene ─┐                                      ┌─ save/prologue.txt
                  ├─▶ C_ConversationPlayer ──読む──────▶ C_DialogueScript ─┤
 C_ResultTalkScene┘      │  （状態・入力）                                  └─ save/result_talk.txt
   （新規）              │
                         ├─ C_TypewriterText   （文字送り・会話音）
                         ├─ C_EmotionDirector  （感情の演出）
                         │     ├─ C_EmotionMix / C_EmotionResidue / C_EmotionCurveSet （計算）
                         │     ├─ C_SpeakerFaceSet / C_EmotionEffect / C_CameraShake  （見た目）
                         │     └─ C_VoiceAnimationSettings / C_Speaker               （声・動き）
                         ├─ C_ChoiceMenu       （選択肢）
                         ├─ C_ScreenTransition （トランジション）
                         └─ C_MessageWindow    （ウィンドウ・話者アイコン・テキスト）

 C_ConversationDebugUI ──▶ 上の部品の設定を ImGui で調整（どのシーンからでも同じ画面）
```

シーンがやることは「どの台本を渡すか」「背景」「会話が終わったらどこへ行くか」だけになる。

```cpp
// 会話シーン側のイメージ
void C_ResultTalkScene::Init()
{
    player.Init();
    player.Play("save/result_talk.txt", sceneName, conditions);  // 台本・場面・クリア結果を渡す
}

void C_ResultTalkScene::Update()
{
    player.Update();
    if (player.IsFinished())
    {
        g_SceneManager.ChangeScene(new C_SelectScene);   // 会話が終わったらセレクトへ
    }
}
```

---

## 4. 台本の書き方

今のセリフの書き方 `[話者][感情:程度]本文` はそのまま使い、行頭が `@` の行を「命令」にする。

```
@scene STAGE1_CLEAR

@if FIRST_CLEAR
[CORE][HAPPY:0.8]やった！ はじめてのパーツだね！
@else
[CORE][HAPPY:0.6]また来てくれたんだ。
@endif

@if RETRY >= 3
[CORE][WORRIED=60,HAPPY=40:0.5]けっこう苦戦してたね…[br]だいじょうぶ？
@endif

@label ASK
[CORE]次のステージも行けそう？
@choice
- まかせて       -> READY
- パーツって何？  -> ABOUT_PARTS

@label ABOUT_PARTS
[CORE][HAPPY:0.6]パーツはね、君のPCを動かすための大事な部品なんだ。
[CORE]……それで、次のステージも行けそう？
@goto ASK                      ← 特別なセリフのあと、元のセリフと同じ選択肢をもう一度出す

@label READY
[CORE][HAPPY:0.9]{m=WAVE:6:4}たのもしい！{/}
@end
```

| 命令 | 意味 |
|---|---|
| `@scene 名前` | 台本の始まり（1 つのファイルに複数書ける） |
| `@if 条件` / `@else` / `@endif` | 条件で分ける（`FIRST_CLEAR`、`RETRY >= 3`、`STAGE == 2` など） |
| `@label 名前` / `@goto 名前` | 飛び先の目印と、そこへ飛ぶ |
| `@choice` と `- 文 -> ラベル` | 選択肢を出し、選んだラベルへ飛ぶ |
| `@end` | 会話を終える（終了トランジションへ） |
| `[wait=秒]`（文の中） | 文の途中で間を置く |

**同じ選択肢の繰り返し**は、`@label` と `@goto` で元の質問に戻ることで書ける（上の `ABOUT_PARTS`）。
必要になったら、一度選んだ選択肢を次から出さない書き方（`- 文 -> ラベル [once]`）も足せる。

---

## 5. 入力

| 状態 | キー | 動き |
|---|---|---|
| Typing（文字送り中） | Enter | 全文を表示する（次のセリフには進まない） |
| WaitAdvance（▼ を表示中） | Enter | 次の命令へ進む |
| Choosing（選択肢） | ↑ / ↓ | カーソルを動かす（端まで行ったら反対側へ回る） |
| Choosing（選択肢） | Enter | 決定して、選んだラベルへ飛ぶ |
| TransitionIn / TransitionOut | — | 受け付けない |

---

## 6. トランジション（`C_ScreenTransition`）

- 画面全体に黒い板を重ね、透明度を時間で変えて「暗くする（FadeOut）」「明るくする（FadeIn）」を行う
- シーンの切り替え（`C_SceneManager::ChangeScene`）はその場で切り替わるため、
  **リザルト側で暗くしきってから会話シーンに切り替え、会話シーン側で暗い状態から明るくする**
- 会話の開始トランジション中は、背景とキャラクターだけを描き、ウィンドウ・話者アイコン・テキストは出さない（2-1 の 3）

```
リザルト画面：Enter → FadeOut 開始 → 暗くなりきったら ChangeScene(会話シーン)
会話シーン　：暗い状態から開始 → FadeIn（背景・キャラのみ）→ 明るくなりきったらウィンドウを表示
　　　　　　　 @end → FadeOut → 暗くなりきったら ChangeScene(セレクト)
```

---

## 7. 会話に渡すクリア結果

| 名前 | 内容 | 取り方 |
|---|---|---|
| `STAGE` | クリアしたステージの番号 | リザルト画面から渡す |
| `FIRST_CLEAR` | 初めてのクリアか | ゲームシーンでクリアを記録する**前**に調べて渡す（今は記録した後にリザルトへ移るため） |
| `RETRY` | やり直した回数 | 新しく数える（数え方は未決定） |

選択肢の結果は、その会話の中だけで使い、会話が終わったら忘れる（保存しない）。

---

## 8. 実装の順番

| 段階 | 内容 | 確かめられること |
|---|---|---|
| **1. 部品に分けて名前を変える** | 3-2・3-3 のとおり `C_PrologueScene` から部品を取り出す。プロローグはそれを使う形にする | プロローグの見た目・動きが今までと同じ |
| **2. 台本の命令** | `@scene` `@label` `@goto` `@choice` `@if` `@end`、`[wait]` | テスト用の台本で、分岐・選択肢の繰り返しが動く |
| **3. 選択肢とトランジション** | `C_ChoiceMenu`、`C_ScreenTransition` | プロローグで選択肢・フェードが動く |
| **4. 会話シーン** | `C_ResultTalkScene` を作り、リザルト画面から終了トランジション → 会話 → セレクトへ。クリア結果を渡す | 2-1 の流れが最初から最後まで通る |
| **5. 見た目の仕上げ** | 名前の枠、▼、話者ごとの会話音 | 参考作品に近い手触り |

段階 1 は見た目が変わらない作業だが、2 以降のすべての土台になる。

---

## 9. 決定事項と、まだ決めていないこと

### 決定事項

| 項目 | 決定 |
|---|---|
| 会話を差し込む位置 | リザルトで項目を選んだ後 |
| 選択肢 | 入れる。結果はその会話の中だけで使う。分岐のあと同じ選択肢をもう一度出すことがある |
| 会話を変える条件 | ステージ番号・初クリアかどうか・やり直した回数 |
| 見た目 | 今のプロローグのウィンドウに、名前の枠と ▼ を足す |
| 操作 | Enter でセリフを進める／上下キーで選択肢を選ぶ／Enter で決定 |
| 場面の切り替え | リザルトの終了トランジション → 会話の開始トランジション（背景・キャラは表示済み）→ 会話 → 終了トランジション → セレクト |
| 共通の処理 | プロローグと会話シーンで共通の処理は部品にまとめ、場面に依存しない名前にする（3-2・3-3） |

### まだ決めていないこと

1. **リザルトで「次へ」「やり直す」を選んだときも、会話のあとはセレクトに戻るか**
   - 流れの仕様では「会話が終わるとセレクトシーンに戻る」となっている
   - 「次へ」「やり直す」を選んだ場合は、会話のあとそのステージへ進む方が自然かもしれない
2. **やり直した回数の数え方**（そのステージをクリアするまでにゲームを始め直した回数／リザルトで「やり直す」を選んだ回数）
3. **一度見た会話を、次にクリアしたときにも見せるか**（台本ごとに「初回だけ／毎回」を書けるようにする予定）
4. **会話シーンの背景**（ステージの背景を使う／会話用の背景を用意する）
