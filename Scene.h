#pragma once
#include <memory>
#include <vector>
#include "C_GameObject.h"

//Scene クラス
class Scene
{
	protected:

	public:
	// このシーンが保持されるゲームオブジェクトの一覧
	// Scene が破棄されるときに、この配列の中身を delete する
	std::vector<C_GameObject *> objects;

	Scene(){} // コンストラクタ
	virtual ~Scene() // デストラクタ(virtualが必要)
	{
		for(auto o : objects)
		{
			delete o;
		}

		// シーンを削除する
		objects.clear();
	}

	virtual void Init() = 0;		// 背景、プレイヤーの生成など
	virtual void Update() = 0;		// シーン内の全オブジェクトの Update を呼ぶのは SceneManager 側
	virtual void Draw()		// シーン内の全オブジェクトの Draw を呼ぶ
	{
		for(auto o : objects)
		{
			o->Draw();
		}
	}

	virtual void Uninit() = 0;

	// このシーンにいる間、プレイ時間を数えるか（タイトルだけ false にする）
	virtual bool CountsPlayTime() const { return true; }

	// T 型のオブジェクトを生成して、このシーンに追加する関数
	// 例：AddObject<Player>()、AddObject<Enemey>() など
	template<typename T>
	T * AddObject()
	{
		// T は C_GameObject を継承している必要がある
		T * obj = new T();

		obj->scene = this;

		
		// このシーン専用のオブジェっくとリストに追加
		//  Scene が破棄されるときにまとめて delete できるように
		objects.push_back(obj);

		// 生成したオブジェクトの初期化処理を呼ぶ
		//  Init() は純粋仮想関数なので、子クラスの Init が呼び出される
		//obj->Init();

		// 呼び出し元でも操作できるようにポインタを返す
		return obj;
	}
};