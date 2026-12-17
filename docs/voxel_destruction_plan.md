# ボクセルで建物を壊す試作：これからやること

2026-12-17 にメインのPCで始め、常駐PCへ移すために途中で止めた。ブランチは `voxel-destruction`（main の 2db6e46 から分岐）。

## 経緯と決めたこと
- やりたいこと：建物に勢いよくぶつかったり、大砲を撃ったりしたときに、建物が壊れるようにする。
- Web版（スレッドなし、スマホでは物理演算1回に10〜30ms）では無理があるので、**ネイティブのPC版だけ**で試す。Web版には載せない。
- 方式：建物をボクセル（0.25m角、表面だけ）にする。壊した後、地面とつながらなくなった塊は RigidBody にして崩し落とす（Teardown のような方式）。
- 試作は GDScript で書く。Godot は .NET 版ではない（4.7.1 標準版）。重さを測ってから、C++（GDExtension）に移すかを決める。
- まず1棟（`hi_西11号館`、幅24m・奥行き31m・高さ22m、`progress.md` の「西11号館前」の項）だけをテストシーンで試す。本番のマップ（main_scene）は変えない。
- 見た目は角ばったボクセル風になる。本番に入れるかどうかは、試作を見てから決める。
- 担当：仕様・レビュー・ゲームでの確認・動画は Claude（Opus）が担当する。実装は Codex（`gpt-6.1-terra`、effort medium、`-Sandbox workspace-write -WorkDir <このフォルダ>`）に渡す。Codex が使えなければ agy、それも駄目なら sonnet のサブエージェントに渡す。

## 終わったこと
- メインのPCで `git worktree add ../ugokuita-adventure-uec-boxel -b voxel-destruction main` を実行した。
- 公開できない音源（`.gitignore` に書いてある14本）をメインのフォルダからコピーした。リポジトリには入っていないので、ほかのPCでは別に用意する必要がある（鍵は GitHub のシークレット `BGM_KEY` にしか無い）。無くても、音が鳴らないだけで試作は試せるはず（未確認）。
- 取り込み済みのキャッシュ `.godot/` もメインのフォルダからコピーした（取り込みの時間を省くため）。ほかのPCでは `--headless --path . --import` で取り込み直す。

- 2026-12-18 に常駐PCで手順 1〜5 まで進めた（Godot 4.7.1 を `%LOCALAPPDATA%\Programs\Godot\` に入れ、音源は仮の音で代用）。結果と重さは `progress.md` の「ボクセルで建物を壊す試作」。残りは手順 6（方針を決める）。

## 常駐PCで再開する手順
1. `git fetch` してから `voxel-destruction` ブランチを取り出す（worktree でも、別のクローンでもよい）。
2. Godot 4.7.1 で `--headless --path . --import` を実行する（ugokuita-neo.glb などが大きいので時間がかかる）。
3. 下の「Codex への指示」を指示ファイルにして、ラッパー（Linux なら `~/.claude/scripts/codex-exec.sh --prompt-file … --out-file … --model gpt-6.1-terra --effort medium --sandbox workspace-write --workdir <このフォルダ>`）で渡す。指示の中の Godot の場所と作業フォルダは、そのPCの場所に書き換える。
4. 返ってきたものをレビューする。テストシーン `tests/voxel_destruction_test.tscn` をエディタで実行し、激突と大砲（F キー）で壊れること、塊が崩れ落ちること、計測の表示（壊したときの内訳 ms）を確かめる。
5. Movie Maker で動画を書き出してユーザーに渡す。
6. 重さの結果を見て、次の方針を決める（このまま GDScript でよいか／C++ に移すか／ボクセルの大きさ／本番のマップに入れるか）。
7. 区切りごとに `progress.md` に追記し、日本語のメッセージで細かくコミットする。

## Codex への指示（そのまま渡せる形）

### 課題: 建物をボクセルで壊せる試作（Godot 4.7.1、GDScript）

作業フォルダ: D:\document\Program\Godot\ugokuita-adventure-uec-boxel（git worktree、ブランチ voxel-destruction）。このフォルダの外は触らない。git commit はしない（レビュー後にこちらでコミットする）。

Godot の実行ファイル: "C:\Program Files\Godot\Godot_v4.7.1-stable_win64\Godot_v4.7.1-stable_win64_console.exe"
GDScript は静的型付け（`var x: int` / `:=`）で書く。警告を出さない。コメントは日本語。

## 目的
既存のゲーム（三輪の機体 `res://src/vehicle/car.tscn` で走る）で、建物1棟をボクセル（0.25m角）にして、
(1) 機体の激突 (2) 大砲（F キー）で壊せるようにし、地面とつながらなくなった部分は崩れ落ちるようにする。
試作なので、計測用の表示を必ず付ける（下記「計測」）。本番のマップ（main_scene）は変えない。

## 1. ボクセル化ツール `tools/voxelize_building.gd`（extends SceneTree、ヘッドレスで実行）
- 実行: `<godot> --headless --path . --script res://tools/voxelize_building.gd -- <建物名の先頭> <出力.res>`
  既定は建物名 `hi_西11号館`、出力 `res://voxel/data/west11.res`。
- `res://assets/models/uec-all-v2.glb` を PackedScene として読み、instantiate して root に add_child し、1フレーム待ってから global_transform を使う。
- 名前が引数で始まるノード（最初に見つかったもの）の下の MeshInstance3D をすべて集める（`_col` の付く StaticBody/CollisionShape は無視）。メッシュの全三角形をワールド座標にする。
- ボクセル化（0.25m）: 各三角形の上を、重心座標で間隔 0.1m 以下の点に分けて打ち、点の入るボクセルを埋める（表面だけ。中は詰めない）。境界ボックスは全三角形の AABB を 1 ボクセル広げたもの。
- 保存するリソース `res://voxel/voxel_data.gd`（class_name VoxelData extends Resource）:
  `@export var voxel_size: float`、`@export var origin: Vector3`（グリッド (0,0,0) の角のワールド座標）、`@export var size: Vector3i`、`@export var cells: PackedByteArray`（0=空、1=壁。インデックス = x + size.x*(y + size.y*z)）、`@export var source_name: String`。
- 出力の最後に、グリッドの大きさ・埋まったボクセル数・AABB・かかった時間を print する。
- 実行して `res://voxel/data/west11.res` を作り、print の結果をこの課題の報告に書く。

## 2. ボクセルの建物 `res://voxel/voxel_building.gd`（class_name VoxelBuilding extends Node3D）
- `@export var data: VoxelData`。`_ready` で cells を複製して持つ（リソースは書き換えない）。ノードの位置は data.origin に合わせ、グリッドはノードのローカル座標で扱う（シーンで別の場所に動かせるように、ワールド ↔ グリッドの変換は global_transform を通す）。
- チャンク 16×16×16。チャンクごとに MeshInstance3D と、1つの StaticBody3D の下の CollisionShape3D（ConcavePolygonShape3D、backface_collision=false）を持つ。
- メッシュ化: 壁ボクセルの6面のうち、隣が空（グリッド外も空）の面だけ四角形2枚を出す（グリーディーにはしない）。法線あり。頂点色 = 建物の色 sRGB (0.77, 0.703, 0.621) にボクセル座標のハッシュで明るさ ±4% のむらを付ける。マテリアルは StandardMaterial3D（vertex_color_use_as_albedo、roughness 1.0）を全チャンクで共有。当たり判定は同じ面の三角形。
- StaticBody3D は collision_layer=1, collision_mask=0、グループ "voxel_building" に入れる。
- `func carve_sphere(world_pos: Vector3, radius: float) -> int`: 球の中のボクセルを消し、触ったチャンク（境界の隣のチャンクも）を作り直し、消えた数を返す。その後「つながりの判定」を行う。
- つながりの判定: グリッドの y=0〜1 の層（地面に接する部分）の壁ボクセルを「地面につながっている」とする。消したボクセルの6近傍に残っている壁ボクセルそれぞれから深さ優先探索（スタック、6近傍。スタックには下(−y)の隣を最後に積んで、下へ先に進む）を行い、地面につながったボクセルに着いた時点でその探索を打ち切る（つながっている）。着かずに探索し尽くしたら、その集合を「浮いた塊」とする。訪問済みの印は1回の判定の中で共有する。
- 浮いた塊の処理:
  - 24 ボクセル未満: グリッドから消すだけで、その中心から一度だけの破片パーティクル（後述）を出す。
  - 24 以上: グリッドから消し、塊を RigidBody3D にする（`res://voxel/voxel_debris.gd`）。メッシュは同じ方法で作り（塊だけの小さなグリッド）、当たり判定は塊のボクセルの角の点から作る ConvexPolygonShape3D 1つ（点が多すぎるときは外側の面の角だけ使う）。質量 = ボクセル数 × 0.25³ × 600 kg/m³（重すぎて機体が飛ばないように軽めにする）。初速は 0。
- 破片の RigidBody3D（voxel_debris.gd）: collision_layer = 1<<5（レイヤー6）、collision_mask = 1（建物・地面）。破片同士は当たらない。continuous_cd=true。出してから 12 秒たつか、止まって 3 秒たったら、0.5 秒かけて縮めて消す。同時に存在できる破片の数は 24（`MAX_DEBRIS`）。超えたら一番古いものを即消す。
- 破片パーティクル: CPUParticles3D、one_shot、粒は 0.12m の BoxMesh（建物の色）、40 粒、ばらまいて重力で落ち、1.5 秒で消える。グラフィックスは GL Compatibility なので GPUParticles は使わない。
- 計測: carve_sphere の中で、消す処理・つながりの判定・メッシュの作り直し・当たり判定の作り直し・塊の処理それぞれの時間（Time.get_ticks_usec）を測り、`last_stats: Dictionary` に入れる。生きている壁ボクセル数も持つ。

## 3. 大砲 `res://voxel/cannon.gd`（Node、機体に付けて使う）
- F キー（physical_keycode 70）で撃つ。project.godot に入力アクション `fire`（F キー）を追加してよい。0.35 秒のクールダウン。
- 砲弾はノードを持つ Node3D（小さな黒い球 半径 0.15m の MeshInstance3D）で、物理演算の RigidBody は使わない。毎物理フレーム、速度（初速 70m/s、重力 9.8）で進め、前の位置から今の位置へ PhysicsRayQueryParameters3D を飛ばす（mask=1、機体は除外）。当たったら:
  - 当たったコライダーがグループ "voxel_building" の StaticBody なら、その親の VoxelBuilding の `carve_sphere(当たった点, 2.0)`。
  - どこに当たっても爆発の演出（明るい OmniLight3D を 0.15 秒、煙と破片の CPUParticles3D）を出し、半径 5m 内の破片（レイヤー6 の RigidBody）を外向きに押す（apply_central_impulse、距離で減衰、質量に比例）。
  - 4 秒たったら消える。
- 撃つ向き: 現在のカメラ（get_viewport().get_camera_3d()）の画面中央から 300m の光線を飛ばした先（当たらなければ 300m 先）に向けて、機体の前 1.2m・上 0.6m から撃つ。

## 4. 激突で壊す `res://voxel/crash_breaker.gd`（Node、テストシーンに置く）
- 機体（VehicleBody3D）の速度を毎物理フレーム記録し、直近 0.3 秒の中で一番速かったときの水平速度（ベクトル）を持つ。
- 直近 0.3 秒の最大の水平速さが 3m/s 以上で、今の水平速さがその 50% 未満に落ちたフレームで、機体の中心から、その最大速度の向きに 2.5m の光線を飛ばす（mask=1、機体を除外）。voxel_building に当たったら `carve_sphere(当たった点 + 向き*0.3, clamp(0.4 + 0.15*最大速さ, 0.6, 1.6))` を呼ぶ。1回壊したら 0.4 秒は次を壊さない。
- 機体の collision_mask にレイヤー6（破片）を足して、機体が破片に当たるようにする（`car.collision_mask |= 1 << 5`）。

## 5. テストシーン `res://tests/voxel_destruction_test.tscn`（+ 必要ならスクリプト `res://tests/voxel_destruction_test.gd`）
- `res://tests/vehicle_test_stage.tscn` の中身（床・光・空・機体・カメラ）をもとに作る（元のファイルは変えない）。機体の前は +Z。
- VoxelBuilding を1つ置き、data = west11.res。シーンでは建物の底（グリッドの y=0 の面）を床の上面 y=0 に合わせ、建物の XZ の中心が (0, ?, 30) に来るように置く（data.origin の XZ は西11号館のマップ上の位置なので、テストシーンではそれを打ち消す位置に置く）。機体は原点付近で +Z を向いて置く。
- 機体に cannon.gd を付け、crash_breaker.gd を置く。
- 左上に計測の Label（CanvasLayer）: FPS、フレーム時間（ms、直近1秒の平均と最大）、物理フレーム時間（Performance.TIME_PHYSICS_PROCESS）、最後に壊したときの last_stats の内訳（ms）、壁ボクセル数、破片の数、操作説明（F: 大砲）。
- 「プロジェクトの autoload（PowerUps など）が必要か」は、既存の vehicle_test_stage.tscn が単体で動くのと同じ条件にする。

## 6. 確認（ヘッドレスでできる範囲）
- `<godot> --headless --path . --import` が通ること（新しいスクリプトのパースエラーが無いこと）。
- ヘッドレスのテストスクリプト `tools/voxel_bench.gd`（extends SceneTree）を作り、west11.res を読んだ VoxelBuilding を root に置いて、(a) 最初のメッシュ化全体の時間、(b) 壁の途中の点で carve_sphere(半径 2.0) を5回、(c) 1階の柱にあたる部分を広く消して上の階が浮く場面（例: y が 0.5〜3m の層を、建物の長辺の半分の範囲で全部 carve で消す）での last_stats を print する。ヘッドレスでも RigidBody の生成までは動くこと。結果を報告に書く。
- エラーや警告が出たら直す。

## 報告（最後の出力）
作ったファイルの一覧、ボクセル化の結果（グリッドの大きさ・埋まった数）、voxel_bench の数値、気づいた問題・試していないことを日本語で短く書く。
