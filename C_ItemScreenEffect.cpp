#include "C_ItemScreenEffect.h"     // このクラスの宣言
#include "C_GameTime.h"             // 1 フレームの時間
#include "Texture2D.h"              // 画像
#include "Renderer.h"               // 奥行きを書かない描き方（SetDepthEnable）
#include <cmath>                    // fabsf・atan2f
#include <algorithm>                // std::remove_if

using namespace DirectX::SimpleMath;

namespace
{
	// 時間（秒。ゲームの速さの設定に関係なく、実際の時間で進める）
	const float BIG_START = 1.2f;       // 大きな 1 つが出てくる時刻（それまでは、つぶだけが流れる）
	const float BIG_TIME = 1.2f;        // 大きな 1 つが画面を通り過ぎる長さ
	const float COVER_FULL = 0.13f;     // 隠れる時刻の前後この秒数は、画面を完全に覆う
	const float COVER_FADE = 0.12f;     // その外側で、覆いが薄くなっていく秒数
	const float MAX_TIME = 6.0f;        // これより長くは続けない（つぶが画面の外へ出なかったときの保険）

	// 1 秒に出すつぶの数
	const float RAIN_RATE = 70.0f;      // しずく
	const float SPEED_RATE = 60.0f;     // 矢印
	const float CONFETTI_RATE = 160.0f; // 紙吹雪

	// 奥行き（小さいほど手前。バー -4.0 〜 -4.9 より手前に描く）
	const float Z_PARTICLE = -5.0f;     // つぶ（1 つごとに少しずつ手前にする）
	const float Z_COVER = -5.3f;        // 画面を覆う板
	const float Z_BIG = -5.5f;          // 大きな 1 つ
	const float Z_TINT = -3.0f;         // 感情の色（ゲームの画面より手前、バーより奥）

	const float SCREEN_W = 1280.0f;     // 画面の幅
	const float SCREEN_H = 720.0f;      // 画面の高さ

	// 紙吹雪の色（赤・橙・黄・緑・青・藍・紫）
	const Color RAINBOW[] = {
		{1.0f,0.15f,0.15f,1},{1.0f,0.55f,0.0f,1},{1.0f,0.9f,0.1f,1},{0.1f,0.75f,0.3f,1},
		{0.1f,0.45f,1.0f,1},{0.25f,0.2f,0.7f,1},{0.6f,0.25f,0.85f,1},
	};
	const int RAINBOW_COUNT = sizeof( RAINBOW ) / sizeof( RAINBOW[0] );     // 色の数

	const Color RAIN_COLOR( 0.55f,0.8f,1.0f,0.95f );       // 降るしずくの色（画像の白に、この水色をかける）
	const Color RAIN_BIG_COLOR( 0.78f,0.9f,1.0f,1.0f );     // 大きなしずくと、画面を覆う板の色（少し薄い水色）
}

// =============================================================================================================================================
// 画像を読み込む
// =============================================================================================================================================
void C_ItemScreenEffect::Init( )
{
	const char * paths[] = {"assets/texture/Game/effect_rain.png","assets/texture/Game/effect_speed.png","assets/texture/Game/Item_01.png","assets/texture/Common/White.png"};     // 読み込むファイル
	Texture2D ** textures[] = {&rainTex,&speedTex,&squareTex,&whiteTex};     // 入れる先（paths と同じ順番）
	// 画像の数だけ
	for(int i = 0; i < 4; i++)
	{
		*textures[i] = new Texture2D( );            // 作る
		(*textures[i])->SetTexture( paths[i] );     // 読み込むファイル
		(*textures[i])->Init( );                    // 読み込む
	}

	rng.seed( std::random_device{ }( ) );   // 乱数の種（毎回ちがう降り方にする）
	playing = false;                        // 何もしていない状態から始める
	swapEvent = false;
	particles.clear( );
}

// =============================================================================================================================================
// 画像を片付ける
// =============================================================================================================================================
void C_ItemScreenEffect::Uninit( )
{
	// 画像の数だけ
	for(Texture2D ** tex : {&rainTex,&speedTex,&squareTex,&whiteTex})
	{
		// 作っていれば
		if(*tex != nullptr)
		{
			(*tex)->Uninit( );      // 解放
			delete *tex;            // 消す
			*tex = nullptr;         // 消したことが分かるように
		}
	}
	particles.clear( );
}

// =============================================================================================================================================
// min 〜 max の乱数
// =============================================================================================================================================
float C_ItemScreenEffect::Random( float min,float max )
{
	std::uniform_real_distribution<float> dist( min,max );     // min 〜 max で、どの値も同じ出やすさ
	return dist( rng );
}

// =============================================================================================================================================
// 演出を始める
// =============================================================================================================================================
void C_ItemScreenEffect::Start( ITEM usedItem )
{
	item = usedItem;            // 使ったアイテム
	playing = true;             // 始まった
	swapEvent = false;          // 隠れた出来事はまだ無い
	swapped = false;            // まだ隠れていない
	timer = 0.0f;               // 時間を 0 から
	spawnTimer = 0.0f;
	particles.clear( );         // 前のつぶを消す
	bigColor = RAINBOW[static_cast<int>(Random( 0.0f,static_cast<float>(RAINBOW_COUNT) - 0.001f ))];     // 紙吹雪の大きな 1 枚の色
}

// =============================================================================================================================================
// 使ったアイテムのつぶの画像
// =============================================================================================================================================
Texture2D * C_ItemScreenEffect::GetTexture( ) const
{
	// アイテムの種類で分ける
	switch(item)
	{
		// 雨雲なら
		case RAINCLOUDS:
			return rainTex;     // しずく

		// 目覚ましなら
		case TIMER:
			return speedTex;    // 矢印

		// 紙吹雪なら
		default:
			return squareTex;   // 四角
	}
}

// =============================================================================================================================================
// つぶの画像の 高さ ÷ 幅（読めなければ 1）
// =============================================================================================================================================
float C_ItemScreenEffect::GetAspect( ) const
{
	Texture2D * tex = GetTexture( );        // つぶの画像
	// 画像が無いか、幅が読めなければ
	if(tex == nullptr || tex->GetImageWidth( ) <= 0)
	{
		return 1.0f;        // 正方形として扱う
	}
	return static_cast<float>(tex->GetImageHeight( )) / static_cast<float>(tex->GetImageWidth( ));
}

// =============================================================================================================================================
// つぶを 1 つ出す（アイテムごとに、出る場所・動き・色が違う）
// =============================================================================================================================================
void C_ItemScreenEffect::SpawnParticle( )
{
	Particle p;                 // 新しいつぶ
	p.spin = 0.0f;              // 回るのは紙吹雪だけ
	p.color = {1,1,1,1};        // 画像の色のまま

	// アイテムの種類で分ける
	switch(item)
	{
		// 雨雲なら（上から左下へ斜めに降る。左へ流れる分、右に広めに出す）
		case RAINCLOUDS:
			p.pos = {Random( -SCREEN_W * 0.5f,SCREEN_W * 0.5f + 250.0f ),SCREEN_H * 0.5f + 60.0f,0.0f};
			p.vel = {-220.0f,Random( -1250.0f,-950.0f ),0.0f};
			p.width = Random( 16.0f,26.0f );
			p.rot = atan2f( p.vel.x,-p.vel.y );     // しずくのとがった先を、進む向きの反対（上）へ傾ける
			p.color = RAIN_COLOR;     // 白いしずくに水色をかける（明るい壁の上でも見えるように）
			break;

		// 目覚ましなら（下から上へ、まっすぐ速く）
		case TIMER:
			p.pos = {Random( -SCREEN_W * 0.5f,SCREEN_W * 0.5f ),-SCREEN_H * 0.5f - 100.0f,0.0f};
			p.vel = {0.0f,Random( 1300.0f,1900.0f ),0.0f};
			p.width = Random( 28.0f,44.0f );
			p.rot = 0.0f;
			p.color = {1,1,1,0.85f};
			break;

		// 紙吹雪なら（上からひらひら降る。七色のどれか）
		default:
			p.pos = {Random( -SCREEN_W * 0.5f,SCREEN_W * 0.5f ),SCREEN_H * 0.5f + 30.0f,0.0f};
			p.vel = {Random( -60.0f,60.0f ),Random( -420.0f,-260.0f ),0.0f};
			p.width = Random( 10.0f,20.0f );
			p.rot = Random( 0.0f,6.28f );
			p.spin = Random( -6.0f,6.0f );
			p.color = RAINBOW[static_cast<int>(Random( 0.0f,static_cast<float>(RAINBOW_COUNT) - 0.001f ))];
			break;
	}
	particles.push_back( p );       // 一覧に足す
}

// =============================================================================================================================================
// 大きな 1 つの通り道
// startY → endY へまっすぐ動き、swapY を通るときに画面を隠す（感情が変わる）
// 雨雲のしずくは、丸い所（下の方）が画面のまん中に来たときに隠す（とがった先では画面を覆いきれない）
// =============================================================================================================================================
void C_ItemScreenEffect::GetBigPath( float & startY,float & endY,float & swapY,float & width ) const
{
	// アイテムの種類で分ける
	switch(item)
	{
		// 雨雲なら（上から下へ）
		case RAINCLOUDS:
		{
			width = 1900.0f;                            // 丸い所が画面の対角線（約 1470）より大きくなる幅
			float h = width * GetAspect( );             // 高さ
			startY = SCREEN_H * 0.5f + h * 0.5f;        // 下の端が画面の上端にある
			endY = -SCREEN_H * 0.5f - h * 0.5f;         // 上の端が画面の下端にある
			swapY = h * 0.5f - width * 0.5f;            // 丸い所の中心（下の端から幅の半分だけ上）が、画面のまん中に来る位置
			break;
		}

		// 目覚ましなら（下から上へ）
		case TIMER:
		{
			width = 1500.0f;
			float h = width * GetAspect( );
			startY = -SCREEN_H * 0.5f - h * 0.5f;       // 上の端が画面の下端にある
			endY = SCREEN_H * 0.5f + h * 0.5f;          // 下の端が画面の上端にある
			swapY = 0.0f;                               // まん中が画面のまん中に来たとき
			break;
		}

		// 紙吹雪なら（上から下へ。回るので、対角線の分だけ外から出す）
		default:
		{
			width = 1700.0f;
			startY = SCREEN_H * 0.5f + width * 0.75f;
			endY = -SCREEN_H * 0.5f - width * 0.75f;
			swapY = 0.0f;
			break;
		}
	}
}

// =============================================================================================================================================
// 画面が隠れる時刻（大きな 1 つが swapY を通る時刻）
// =============================================================================================================================================
float C_ItemScreenEffect::GetSwapTime( ) const
{
	float startY,endY,swapY,width;                      // 通り道
	GetBigPath( startY,endY,swapY,width );              // もらう
	float rate = (startY - swapY) / (startY - endY);    // 通り道のどこで隠れるか（0 〜 1）
	return BIG_START + BIG_TIME * rate;
}

// =============================================================================================================================================
// 画面を覆う色（大きな 1 つと同じ色にして、つなぎ目を目立たせない）
// =============================================================================================================================================
Color C_ItemScreenEffect::GetCoverColor( ) const
{
	// アイテムの種類で分ける
	switch(item)
	{
		// 雨雲なら
		case RAINCLOUDS:
			return RAIN_BIG_COLOR;              // 大きなしずくの中の色

		// 目覚ましなら
		case TIMER:
			return {0.067f,0.067f,0.067f,1.0f};     // 矢印の黒（画像の RGB 17）

		// 紙吹雪なら
		default:
			return bigColor;                    // 大きな 1 枚と同じ色
	}
}

// =============================================================================================================================================
// 毎フレーム呼ぶ
// ｜つぶを出す（画面が隠れるまで）・動かす・画面の外へ出たら消す
// ｜画面が隠れる時刻を過ぎたら、TakeSwap の出来事を 1 回だけ立てる
// ｜大きな 1 つが通り過ぎて、つぶも全部消えたら終わる
// =============================================================================================================================================
void C_ItemScreenEffect::Update( )
{
	// 演出の途中でなければ
	if(!playing)
	{
		return;     // 何もしない
	}

	float dt = C_GameTime::RealDelta( );    // 1 フレームの時間
	timer += dt;                            // 時間を進める

	// まだ隠れていなければ（隠れた後は、つぶを増やさない。覆いが晴れたら、残りが流れ去っていく）
	if(!swapped)
	{
		float rate = (item == RAINCLOUDS) ? RAIN_RATE : (item == TIMER) ? SPEED_RATE : CONFETTI_RATE;     // 1 秒に出す数
		spawnTimer += dt * rate;            // 出す分をためる
		// 1 つ分以上たまっている間
		while(spawnTimer >= 1.0f)
		{
			SpawnParticle( );               // 1 つ出す
			spawnTimer -= 1.0f;
		}
	}

	// つぶの数だけ
	for(Particle & p : particles)
	{
		p.pos += p.vel * dt;    // 動かす
		p.rot += p.spin * dt;   // 回す
	}

	// 画面の外へ出たつぶを消す（上へ流れる矢印は上の外、ほかは下の外）
	float outY = SCREEN_H * 0.5f + 200.0f;      // これより外なら消す
	particles.erase( std::remove_if( particles.begin( ),particles.end( ),[outY](const Particle & p)
	{
		return p.pos.y < -outY || p.pos.y > outY + 100.0f;
	} ),particles.end( ) );

	// まだ隠れていなくて、隠れる時刻を過ぎたら
	if(!swapped && timer >= GetSwapTime( ))
	{
		swapped = true;         // 隠れた
		swapEvent = true;       // ゲームシーンに知らせる（ここで感情を変える）
	}

	// 大きな 1 つが通り過ぎて、つぶも残っていないか、長すぎたら
	if((timer >= BIG_START + BIG_TIME && particles.empty( )) || timer >= MAX_TIME)
	{
		playing = false;        // 終わり
		particles.clear( );
	}
}

// =============================================================================================================================================
// 画面が隠れた瞬間だけ true を返す（受け取ったら false に戻る）
// =============================================================================================================================================
bool C_ItemScreenEffect::TakeSwap( )
{
	bool happened = swapEvent;      // 写す
	swapEvent = false;              // 戻す
	return happened;
}

// =============================================================================================================================================
// 画面の部品として描く
// 順番：つぶ → 画面を覆う板 → 大きな 1 つ（奥行きは書かないので、あとに描いたものが手前に見える）
// =============================================================================================================================================
void C_ItemScreenEffect::Draw( )
{
	// 演出の途中でなければ
	if(!playing)
	{
		return;     // 描かない
	}

	Texture2D * tex = GetTexture( );        // つぶの画像
	float aspect = GetAspect( );            // 高さ ÷ 幅
	// 画像が無ければ
	if(tex == nullptr)
	{
		return;
	}
	tex->SetUV( 0.0f,0.0f,1.0f,1.0f );      // 画像の全体を使う

	// 奥行きを書かずに描く（書くと、あとから描くオプション画面などが隠れる。重なりは、描く順番で決まる）
	Renderer::SetDepthEnable( false );

	// つぶの数だけ（後のものほど少しずつ手前に）
	for(size_t i = 0; i < particles.size( ); i++)
	{
		const Particle & p = particles[i];      // このつぶ
		float z = Z_PARTICLE - static_cast<float>(i) * 0.0003f;     // 奥行き
		float h = (item == CONFETTI) ? p.width : p.width * aspect;  // 高さ（紙吹雪は正方形）
		tex->Draw( {p.pos.x,p.pos.y,z},{0,0,p.rot},{p.width,h,1.0f},p.color );     // 描く
	}

	float swapTime = GetSwapTime( );                    // 隠れる時刻
	float distance = fabsf( timer - swapTime );         // 隠れる時刻からどれだけ離れているか
	float cover = (COVER_FULL + COVER_FADE - distance) / COVER_FADE;    // 近いほど 1 に近づく
	cover = (cover < 0.0f) ? 0.0f : (cover > 1.0f) ? 1.0f : cover;    // 0 〜 1 に収める
	// 覆っているなら
	if(cover > 0.0f)
	{
		Color c = GetCoverColor( );     // 覆う色
		c.w = cover;                    // 透明度
		whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
		whiteTex->Draw( {0.0f,0.0f,Z_COVER},{0,0,0},{SCREEN_W,SCREEN_H,1.0f},c );     // 画面全体を覆う
	}

	// 大きな 1 つが出ている時間なら
	if(timer >= BIG_START && timer <= BIG_START + BIG_TIME)
	{
		float startY,endY,swapY,width;                          // 通り道
		GetBigPath( startY,endY,swapY,width );                  // もらう
		float t = (timer - BIG_START) / BIG_TIME;               // 進み具合（0 〜 1）
		float y = startY + (endY - startY) * t;                 // 今の位置
		float h = (item == CONFETTI) ? width : width * aspect;  // 高さ
		float rot = (item == CONFETTI) ? t * 1.5f : 0.0f;       // 紙吹雪の 1 枚だけ、ゆっくり回す
		Color c = (item == CONFETTI) ? bigColor : (item == RAINCLOUDS) ? RAIN_BIG_COLOR : Color( 1,1,1,1 );     // 紙吹雪・雨雲は色をかける
		tex->Draw( {0.0f,y,Z_BIG},{0,0,rot},{width,h,1.0f},c ); // 描く
	}

	Renderer::SetDepthEnable( true );       // 元に戻す
}

// =============================================================================================================================================
// 感情に合わせて、ゲームの画面に色を重ねる
// ｜にっこり（紙吹雪）　… 明るく暖かい色（画面が明るくなる）
// ｜しょんぼり（雨雲）　… 青みのある黒（画面の明るさが下がる）
// ｜せっかち（目覚まし）… 危険を知らせる赤
// それ以外の感情と、感情が無いときは重ねない
// =============================================================================================================================================
void C_ItemScreenEffect::DrawTint( bool hasEmotion,EmotionType emotion ) const
{
	// 感情が無いか、板が無ければ
	if(!hasEmotion || whiteTex == nullptr)
	{
		return;     // 重ねない
	}

	Color tint;     // 重ねる色（w が濃さ）
	// 感情で分ける
	switch(emotion)
	{
		// にっこりなら
		case HAPPY:
			tint = {1.0f,0.95f,0.75f,0.22f};    // 明るいクリーム色
			break;

		// しょんぼりなら
		case SAD:
			tint = {0.0f,0.02f,0.08f,0.35f};    // 少し青みのある黒
			break;

		// せっかちなら
		case IMPATIENCE:
			tint = {1.0f,0.1f,0.05f,0.18f};     // 危険を知らせる赤
			break;

		// それ以外なら
		default:
			return;     // 重ねない
	}

	// 奥行きを書かずに描く（書くと、あとから描く奥行きの大きい部品（オプション画面など）が、この板に隠れて見えなくなる）
	Renderer::SetDepthEnable( false );
	whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
	whiteTex->Draw( {0.0f,0.0f,Z_TINT},{0,0,0},{SCREEN_W,SCREEN_H,1.0f},tint );     // 画面全体に薄く重ねる
	Renderer::SetDepthEnable( true );       // 元に戻す
}
