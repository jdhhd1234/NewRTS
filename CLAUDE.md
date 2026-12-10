# Modern C++20 작성규칙(필수로 읽기)

1. 스마트 포인터는 진짜 필요할때만 쓰고 가급적 사용하지 않는다.
2. std::vector을 최대한 활용한다.
3. C언어에 쓰이는 malloc, free, gets_s, scanf같은 문법을 절떄 쓰지 않는다 만약 쓴다면 STL에서 찾아서 써라.
- STL애서 쓸때도 이상한 마이너 한게 아니라 메이저 C++초급자도 알정도로.
4. 하나의 class가 거대하게 커지는 God Class를 금지한다.
5. 데이터는 struct 로직은 class이 규칙을 무조껀 준수해라.

```cpp
#include "basic/basic_loop.hpp"
#include "system_3d/system3D.hpp"
#include "PCG_System/assetLoader/asset_loader.hpp"
#include "PCG_System/assetLoader/fbx_loader.hpp"

#include <raylib.h>
#include <iostream>

void MainLoop::mainDraw()
{
    DisableCursor();
    
    SetTargetFPS(60);

    // setting is here
    ModelLoaderAuto loaderAuto;

    /*
    loaderAuto.InitalizeAsset(
        "C:/Users/kym10/Documents/VSCodeProj/PCGEngine/src/asset_test/castle.obj",
        "C:/Users/kym10/Documents/VSCodeProj/PCGEngine/src/asset_test/castle_diffuse.png"
    );
    */

    FBXLoader fbx_loader(
        "C:/Users/kym10/Documents/VSCodeProj/PCGEngine/src/asset_test/fbx_test/Fanal_Laurisilva_Tree_dtre_Raw/Fanal_Laurisilva_Tree_dtre_Raw.fbx"
    );

    // Camera3D
    Camera3D camsetting = basic3d.Basic3DCamSetting();

    // Main game loop
    while (!WindowShouldClose())    // Detect window close button or ESC key
    {
        // Update
        //----------------------------------------------------------------------------------
        UpdateCamera(&camsetting, CAMERA_FREE);
        // TODO: Update your variables here
        //----------------------------------------------------------------------------------

        // Draw
        //----------------------------------------------------------------------------------
        BeginDrawing();

            ClearBackground(RAYWHITE);

            basic3d.Draw3DStartEnd(camsetting, loaderAuto, fbx_loader);

            // [FOR DEBUG] std::cout << camsetting.position.x << camsetting.position.y << camsetting.position.z;

        EndDrawing();
        //----------------------------------------------------------------------------------
    }

    // loaderAuto.DisalbeAsset();
}
```

```hpp
#pragma once
#include "system_3d/system3D.hpp"

class MainLoop
{
public:
    void mainDraw();

private:
    Basic3D basic3d;
};
```

```hpp
#pragma once
#include <raylib.h>

class BasicWindow
{
public:

    BasicWindow(const int screenWidth, const int screenHeight)
    {
        InitWindow(screenWidth, screenHeight, "Basic PCG");
    }

    ~BasicWindow()
    {
        CloseWindow();
    }
};
```

여기있는 기술적 문제까지 재현하라는것은 절때 아님.