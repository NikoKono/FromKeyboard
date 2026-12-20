#pragma once                    // このヘッダーを 1 回だけ読み込む（何度 #include されても 2 回目以降は読み飛ばす）
#include <string>               // std::string（ファイルのパス・ID・表示名）
#include <vector>               // std::vector（メッシュ・曲線などの一覧）
#include <memory>               // std::unique_ptr（画像・マテリアルを自動で解放するポインタ）
#include <wrl/client.h>         // Microsoft::WRL::ComPtr（DirectX の部品を自動で Release するポインタ）
#include "SimpleMath.h"         // Vector3・Color・Matrix などの数学の型（DirectX::SimpleMath）
#include "Renderer.h"           // 描画の土台（デバイス・ブレンド・ワールド行列。VERTEX_3D もここ）
#include "Shader.h"             // シェーダー（頂点・ピクセル）
#include "Texture.h"            // 画像（Texture）
#include "Material.h"           // マテリアル（色と、画像を使うか）
#include "VertexBuffer.h"       // 頂点バッファ
#include "IndexBuffer.h"        // インデックスバッファ（三角形をどの頂点で作るか）

// Cubism Core（Live2D 公式の SDK に含まれる、モデルを計算する部分）の型
// ヘッダーは cpp だけで読み込み、ここでは名前だけ宣言しておく（前方宣言。ポインタとして持つだけなら中身はいらない）
struct csmMoc;      // moc3 ファイルを読み込んだもの（モデルの設計図）
struct csmModel;    // 設計図から作ったモデル（パラメータの値と、計算した頂点を持つ）

// ================================================================================================================================================
// Live2D のモデル（moc3）を読み込み、パラメータを動かして描画するクラス
//
// ・Cubism Core（assets/animation/Live2D/Core）でパラメータから頂点を計算し、
// 　このプロジェクトの DirectX11 の描画（Shader / VertexBuffer / Texture）でメッシュを描く
// ・Cubism Framework（公式の描画部分）は使わない簡易版なので、次のものには対応していない
// 　　乗算・オフスクリーンなどの特殊な合成 / 物理演算 / 反転マスク
// 　（これらを使うモデルを読み込んだときは、デバッグ出力に警告を出す）
// ・クリッピングマスクは、ステンシル（画面の点ごとに「描いてよいか」の印を付ける仕組み）で切り抜く
// 　マスクの形はメッシュの形で決まる（マスクの画像の透明な部分は切り抜きに反映しない）
// ・モーションファイル（motion3.json）は、下の C_Live2DMotion で読み込んで再生する
//
// 使い方
// 　Load("～.model3.json") → 毎フレーム SetParameter(...) → Update() → Draw(位置, 高さ)
// ================================================================================================================================================
class C_Live2DModel
{
	public:
	C_Live2DModel() = default;                                  // コンストラクタ（= default：特別なことはせず、メンバーの初期値をそのまま使う）
	~C_Live2DModel() { Release(); }                             // デストラクタ（消えるときに、確保したメモリと画像を解放する）
	C_Live2DModel(const C_Live2DModel&) = delete;               // コピーを禁止する（= delete。コピーすると同じメモリを 2 回解放してしまうため）
	C_Live2DModel& operator=(const C_Live2DModel&) = delete;    // 代入によるコピーも禁止する

	// model3.json を読み込む（中に書かれた moc3 と画像も読み込む。失敗したら false を返し、理由は GetLastError で分かる）
	bool Load(const std::string& model3JsonPath);
	void Release();                                         // 読み込んだものをすべて解放する
	bool IsLoaded() const { return model != nullptr; }      // 読み込めているか（モデルが作られていれば true）

	// ---------- パラメータ（Editor で作った「左目　開閉」などの値。番号で指定する） ----------
	int FindParameter(const char* id) const;        // ID から番号を探す（無ければ -1）
	int GetParameterCount() const;                  // パラメータの数
	const char* GetParameterId(int index) const;    // 番号から ID（例：ParamEyeLOpen）
	float GetParameter(int index) const;            // 今の値
	float GetParameterMin(int index) const;         // 最小値
	float GetParameterMax(int index) const;         // 最大値
	float GetParameterDefault(int index) const;     // 初期値
	int GetParameterKeyCount(int index) const;      // Editor で付けた形（キーフォーム）の数。0 なら動かしても見た目は変わらない
	void SetParameter(int index, float value);      // 値を入れる（範囲外の値は最小〜最大に収める）
	void ResetParameters();                         // すべて初期値に戻す

	// 表示名（cdi3.json に書かれた Editor 上の名前。例：ParamEyeLOpen → 「左目　開閉」。無ければ ID）
	const char* GetParameterName(int index) const;

	// ---------- パーツ（Editor のパーツ。モーションの PartOpacity で使う） ----------
	int FindPart(const char* id) const;             // ID から番号を探す（無ければ -1）
	void SetPartOpacity(int index, float value);    // 不透明度を入れる（0〜1）
	int GetPartCount() const;                       // パーツの数
	const char* GetPartId(int index) const;         // 番号から ID
	const char* GetPartName(int index) const;       // cdi3.json の表示名（無ければ ID）
	int GetPartParent(int index) const;             // 親のパーツ（一番上なら -1）
	int FindPartByName(const std::string& name) const;     // 表示名（無ければ ID）からパーツの番号を探す（無ければ -1）

	// ---------- レイヤー（描くメッシュ = ArtMesh）の表示 ----------
	// Editor の表示とは別に、ゲーム側で描かないメッシュを決める（毎フレーム決め直す）
	int GetDrawableCount() const;                   // メッシュの数
	const char* GetDrawableId(int index) const;     // 番号から ID
	int FindDrawable(const char* id) const;         // ID から番号を探す（無ければ -1）
	int GetDrawableParentPart(int index) const;     // 入っているパーツ（どこにも入っていなければ -1）
	bool IsDrawableHidden(int index) const;         // ゲーム側で隠しているか
	void ResetLayerVisibility();                    // すべて表示する
	// id がパーツなら中のメッシュすべて、メッシュならそのメッシュだけ、表示 / 非表示にする（見つからなければ false）
	bool SetLayerVisible(const std::string& id, bool visible);

	// ツールで項目にマウスを乗せたときに、そのメッシュだけを目立たせる（それ以外を薄く描く）
	// 番号はメッシュ。パーツを目立たせるときは SetHighlightPart。-1 で解除
	void SetHighlightDrawable(int index);       // メッシュ 1 枚を目立たせる
	void SetHighlightPart(int index);           // パーツの中のメッシュすべてを目立たせる

	// パラメータの変更を頂点に反映する（SetParameter のあと、Draw の前に呼ぶ）
	void Update();

	// 描画する
	// pos           … モデルの中心（キャンバスの中心）を置く位置
	// displayHeight … キャンバスの高さを何ピクセルで表示するか
	// color         … 全体に掛ける色（省略すると白 = そのままの色。w は不透明度）
	// flipX         … 左右反転するか（省略すると false）
	void Draw(const DirectX::SimpleMath::Vector3& pos, float displayHeight,
		const DirectX::SimpleMath::Color& color = DirectX::SimpleMath::Color(1, 1, 1, 1), bool flipX = false);

	// キャンバスの 横 / 縦（表示する幅を決めるときに使う）
	float GetCanvasAspect() const;

	const std::string& GetLastError() const { return lastError; }       // 最後に失敗した理由（成功したら空）

	private:
	// Cubism Core のメモリ（決められた境界に合わせて確保する必要がある）
	void* mocMemory = nullptr;      // moc3 を入れるメモリ（64 バイト境界）
	void* modelMemory = nullptr;    // モデルを入れるメモリ（16 バイト境界）
	csmMoc* moc = nullptr;          // mocMemory の中に作った moc
	csmModel* model = nullptr;      // modelMemory の中に作ったモデル（nullptr なら読み込んでいない）

	// キャンバスの情報（モデルの単位 → 中心合わせと拡大に使う）
	float canvasCenterX = 0.0f;     // キャンバスの中心 X（モデルの単位）
	float canvasCenterY = 0.0f;     // キャンバスの中心 Y（モデルの単位）
	float canvasHeight = 1.0f;      // キャンバスの高さ（モデルの単位）
	float canvasAspect = 1.0f;      // キャンバスの 横 / 縦

	// メッシュ 1 枚分の GPU のデータ
	struct DrawableMesh
	{
		std::vector<VERTEX_3D> vertices;            // 頂点（毎フレーム Update で計算し直す）
		std::vector<unsigned int> indices;          // 三角形を作る頂点の番号（読み込んだときから変わらない）
		VertexBuffer<VERTEX_3D> vertexBuffer;       // vertices を GPU に送るバッファ
		IndexBuffer indexBuffer;                    // indices を GPU に送るバッファ
		int textureIndex = 0;                       // 使う画像の番号（textures の何番目か）
		std::vector<int> masks;                     // このメッシュを切り抜くマスクのメッシュの番号（空ならマスクなし）
	};
	std::vector<DrawableMesh> meshes;       // メッシュの一覧（番号は Cubism Core のメッシュの番号と同じ）
	std::vector<int> drawOrder;             // 描く順番（奥から）に並べたメッシュの番号

	std::vector<std::unique_ptr<Texture>> textures;                 // 画像の一覧（unique_ptr なので、clear すると自動で解放される）
	Shader shader;                                                  // 描くときのシェーダー（光の計算をしない、画像をそのまま描くもの）
	std::unique_ptr<Material> material;                             // 色を GPU に送るマテリアル
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> noCullState;      // 裏面も描く設定（Live2D のメッシュは表裏が混ざるため）
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> maskWriteState; // マスクを描くときの設定（奥行きは見ず、描いた点にステンシルの印 1 を付ける）
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> maskTestState;  // 切り抜くメッシュを描くときの設定（印 1 の点にだけ描く）
	Microsoft::WRL::ComPtr<ID3D11BlendState> noColorBlend;          // 色を書き込まない合成（マスクは印を付けるだけで、画面には描かない）

	void DrawMesh(int index);                   // メッシュ 1 枚を描く（画像・頂点・インデックスを GPU に送って描く）
	void DrawClipped(int index);                // マスクで切り抜いてメッシュ 1 枚を描く

	std::vector<std::string> parameterNames;                // パラメータの番号ごとの表示名（cdi3.json から。無ければ ID）
	std::vector<std::string> partNames;                     // パーツの番号ごとの表示名
	std::vector<bool> drawableHidden;                       // メッシュごとの、ゲーム側で描かない設定
	std::vector<bool> drawableHighlight;                    // メッシュごとの、目立たせる設定（どれか 1 つでも true なら、ほかを薄く描く）
	bool IsDrawableInPart(int drawable, int part) const;    // そのパーツ（の中のパーツも含む）に入っているか

	std::string lastError;      // 最後に失敗した理由

	bool Fail(const std::string& message);                      // 失敗したときの後始末（理由を覚えて出力し、解放して false を返す）
	void LoadDisplayInfo(const std::string& cdi3JsonPath);      // cdi3.json から表示名を読む（無くても読み込みは続ける）

	void ReadCanvasInfo();					// キャンバスの情報を読む
	bool LoadTexture(const std::vector<std::string>& texturePaths);				// 画像の作成
	void CreateMesh();						// メッシュとインデックスバッファを作成する
	void CreateShaderAndMaterial();			// シェーダーとマテリアルを作成
	void CreateClippingMaskStates();		// マスク用の設定を作成
};

// ================================================================================================================================================
// モーション（Cubism Editor のアニメーションから書き出した motion3.json）
//
// ・パラメータ（Target: Parameter）とパーツの不透明度（Target: PartOpacity）の曲線に対応
// ・曲線の種類は 直線 / ベジェ / ステップ / 逆ステップ のすべてに対応
// ・フェードイン・アウト、ユーザーデータ（イベント）、Target: Model（全体の不透明度など）は使わない
//
// 使い方
// 　Load("～.motion3.json") → Bind(model)（ID をモデルの番号に直す）→ 毎フレーム Apply(model, 経過秒)
// ================================================================================================================================================
class C_Live2DMotion
{
	public:
	bool Load(const std::string& motion3JsonPath);      // motion3.json を読み込む（失敗したら false）
	bool IsLoaded() const { return loaded; }            // 読み込めているか

	// モデルの中から、曲線が動かすパラメータ・パーツを探す（モデルを読み込み直したら呼び直す）
	void Bind(const C_Live2DModel& model);

	// time 秒の時点の値をモデルに入れる（ループするモーションは長さで割った余りの時刻を使う）
	void Apply(C_Live2DModel& model, float time) const;

	// 曲線ごとに「繰り返す」か「1 回だけ」かを分けて値を入れる
	// loopIds に入っているパラメータの曲線 … loopTime を長さで割った余りの時刻（繰り返す）
	// それ以外の曲線 ………………………………… onceTime（長さを過ぎたら最後の値のまま止まる）
	void ApplySplit(C_Live2DModel& model, float loopTime, float onceTime, const std::vector<std::string>& loopIds) const;

	// パラメータを動かす曲線の ID の一覧（ファイルに書かれた順）
	std::vector<std::string> GetParameterCurveIds() const;

	// 指定のパラメータを動かす曲線があるか
	bool HasParameterCurve(const char* id) const;

	const std::string& GetName() const { return name; }                         // ファイル名（拡張子なし）
	const std::string& GetPath() const { return path; }                         // 読み込んだファイルのパス
	float GetDuration() const { return duration; }                              // モーションの長さ（秒）
	float GetLastKeyTime() const;                                               // 最後に値が変わる時刻（秒。動きが止まったあとの余白を除いた長さ。何も動かなければ 0）
	bool IsLoop() const { return loop; }                                        // Editor で「ループ」にしたか
	int GetCurveCount() const { return static_cast<int>(curves.size()); }       // 曲線の数（static_cast<int>：size_t を int に変換する）

	// モデルに見つからなかった ID（Editor でパラメータを作ったのに moc3 を書き出し直していない、などで起きる）
	const std::vector<std::string>& GetMissingIds() const { return missingIds; }

	const std::string& GetLastError() const { return lastError; }       // 最後に失敗した理由

	private:
	enum class SegmentType { Linear = 0, Bezier = 1, Stepped = 2, InverseStepped = 3 };     // 区間の種類（番号は motion3.json に書かれる番号と同じ）
	enum class TargetType { Parameter, PartOpacity, Other };                                // 曲線が動かすもの（パラメータ / パーツの不透明度 / 使わないもの）

	struct Point { float time, value; };    // 曲線の点（時刻と値）
	// 区間（点と点のあいだを、どの種類の線でつなぐか）
	struct Segment
	{
		SegmentType type;       // 区間の種類
		int start;              // points の何番目から始まるか（終わりは 直線・ステップ：start+1、ベジェ：start+3）
	};
	// 曲線 1 本分（1 つのパラメータ・パーツの、時間による値の変わり方）
	struct Curve
	{
		TargetType target = TargetType::Other;                          // 動かすもの
		std::string id;                                                 // 動かすパラメータ・パーツの ID
		std::vector<Point> points;                                      // 点の一覧（区間どうしで、つなぎ目の点を共有する）
		std::vector<Segment> segments;                                  // 区間の一覧
		int index = -1;                                                 // モデルの中の番号（Bind で決まる。見つからなければ -1）
		float Evaluate(float time, bool beziersRestricted) const;       // time 秒の時点の値を計算する
	};

	std::vector<Curve> curves;              // 曲線の一覧
	std::vector<std::string> missingIds;    // モデルに見つからなかった ID
	std::string name;                       // ファイル名（拡張子なし）
	std::string path;                       // ファイルのパス
	float duration = 0.0f;                  // 長さ（秒）
	bool loop = true;                       // ループするか
	bool beziersRestricted = false;         // ベジェの時間の軸を直線として扱ってよいか（Editor の設定。true なら計算が軽くなる）
	bool loaded = false;                    // 読み込めたか
	std::string lastError;                  // 最後に失敗した理由
};

// ================================================================================================================================================
// 自動まばたき
// 時間がたつと目を閉じて開く。毎フレーム Update して、返ってきた値（1 = 開いている、0 = 閉じている）を目のパラメータに入れる
// ================================================================================================================================================
class C_Live2DBlink
{
	public:
	// 調整できる値（ImGui から変更・保存できる）
	float intervalMin = 2.0f;       // まばたきの間隔（秒）の最小
	float intervalMax = 5.0f;       // まばたきの間隔（秒）の最大（この間でランダムに決める）
	float closeTime = 0.08f;        // 閉じるのにかかる時間（秒）
	float closedTime = 0.05f;       // 閉じたままの時間（秒）
	float openTime = 0.12f;         // 開くのにかかる時間（秒）
	float doubleChance = 0.15f;     // 続けてもう 1 回まばたきする確率（0〜1）
	bool enabled = true;            // まばたきするか（false なら目は開いたまま）

	// 時間を進め、目の開き具合（0〜1）を返す
	float Update(float delta);

	void BlinkNow();                                // すぐにまばたきする（デバッグ用）
	float GetEyeOpen() const { return eyeOpen; }    // 今の目の開き具合（0〜1）

	bool Load(const std::string& path);             // 設定をファイルから読む（開けなければ false）
	bool Save(const std::string& path) const;       // 設定をファイルに保存する（開けなければ false）

	private:
	enum class Phase { Waiting, Closing, Closed, Opening };     // まばたきの段階（待つ → 閉じる → 閉じたまま → 開く）
	Phase phase = Phase::Waiting;                               // 今の段階
	float timer = 0.0f;                                         // 今の段階が始まってからの時間（秒）
	float waitTime = 3.0f;                                      // 次のまばたきまでの時間
	float eyeOpen = 1.0f;                                       // 目の開き具合（1 = 開いている、0 = 閉じている）
	bool hasStarted = false;                                    // 最初の Update で、1 回目の待ち時間を決めたか

	void ScheduleNext(bool allowDouble);    // 次のまばたきまでの時間を決める（allowDouble：続けてもう 1 回を許すか）
};
