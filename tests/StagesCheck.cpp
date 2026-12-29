// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-stages-check.exe: wxl::Stages over a table that notes what it was asked and tells what the check says.

#include "FakeCore.hpp"

#include "wxl/Stages.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    int                g_answer = WXL_OK;
    std::string        g_said;
    WXL_StageCamera    g_camera  = {};
    WXL_StageAdd       g_add     = {};
    WXL_StagePlace     g_place   = {};
    WXL_StageAnimation g_animate = {};
    StageModel         g_heard;
    StageNotice        g_notice;
    void(__cdecl* g_told)(void*, WXL_StageModel, uint32_t, int32_t) = nullptr;

    int Say(const char* what, uint64_t number, uint32_t with = 0)
    {
        return g_said = std::string(what) + " " + std::to_string(number) + " " + std::to_string(with), g_answer;
    }
    int __cdecl Open(WXL_Widget frame, WXL_Stage* stage) { return *stage = g_answer == WXL_OK ? 5 : 0, Say("open", frame); }
    int __cdecl Close(WXL_Stage stage) { return Say("close", stage); }
    int __cdecl SetCamera(WXL_Stage stage, const WXL_StageCamera* camera) { return g_camera = *camera, Say("camera", stage); }
    int __cdecl Add(WXL_Stage stage, const WXL_StageAdd* what, WXL_StageModel* model)
    { return g_add = *what, *model = g_answer == WXL_OK ? 9 : 0, Say("add", stage); }
    int __cdecl Place(WXL_StageModel model, const WXL_StagePlace* place) { return g_place = *place, Say("place", model); }
    int __cdecl Animate(WXL_StageModel model, const WXL_StageAnimation* what) { return g_animate = *what, Say("animate", model); }
    int __cdecl Remove(WXL_StageModel model, uint32_t flags) { return Say("remove", model, flags); }
    int __cdecl OnTold(void(__cdecl* fn)(void*, WXL_StageModel, uint32_t, int32_t), void*) { return g_told = fn, g_answer; }
    int __cdecl Camera(WXL_StageModel model, uint32_t index, WXL_StageCamera* camera)
    { return model == 9 && index == 1 && camera->structSize == sizeof *camera ? camera->x = 7, 1 : 0; }
    int __cdecl Point(WXL_StageModel model, uint32_t attachment, WXL_StagePoint* point)
    { return model == 9 && attachment == 1 && point->structSize == sizeof *point ? point->upZ = 1, 1 : 0; }
    int __cdecl Sequence(WXL_StageModel, uint32_t animation, int32_t variation, uint32_t* ms)
    { return animation == 4 ? *ms = 800 + uint32_t(variation), 1 : 0; }
    int __cdecl   HasBone(WXL_StageModel, uint32_t keyBone) { return keyBone == 26; }
    WXL_StageClothes g_clothes = {};
    int __cdecl      ClientModel(WXL_Stage stage, uint32_t which, WXL_StageModel* model)
    { return *model = g_answer == WXL_OK ? 20 + which : 0, Say("client", stage, which); }
    int __cdecl Wear(WXL_StageModel model, const WXL_StageClothes* clothes)
    { return g_clothes = clothes ? *clothes : WXL_StageClothes{}, Say("wear", model, clothes != nullptr); }
    std::vector<WXL_StageModel> g_behind;
    float                       g_strength = -1;
    int __cdecl                 SetBlur(WXL_Stage stage, const WXL_StageModel* behind, uint32_t count, float strength)
    { return g_behind.assign(behind, behind + count), g_strength = strength, Say("blur", stage, count); }
    WXL_StagesApi g_stages = { sizeof(WXL_StagesApi),
                               WXL_STAGES_API_VERSION,
                               &Open,
                               &Close,
                               &SetCamera,
                               &Add,
                               &Place,
                               &Animate,
                               &Remove,
                               &OnTold,
                               &Camera,
                               &Point,
                               &Sequence,
                               &HasBone,
                               &ClientModel,
                               &Wear,
                               &SetBlur };

    template <class T>
    Error Code(const Result<T>& result) { return result ? Error{} : result.Code(); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    const auto   note = [](StageModel model, const StageNotice& notice) { g_heard = model, g_notice = notice; };
    const Widget frame(nullptr, 3);

    // Absent, as on a client without it.
    Service<Stages>  stages;
    const Stages     none;
    const Stage      closed;
    const StageModel nobody;
    CHECK(!stages && !none && !none.Table() && Code(none.Open(frame)) == Error::Unsupported &&
          Code(none.OnTold(note)) == Error::Unsupported);
    CHECK(!closed && !closed.Id() && Code(closed.Close()) == Error::Denied && Code(closed.SetCamera(StageCamera())) == Error::Denied &&
          Code(closed.Add(ModelToAdd(1u))) == Error::Denied);
    CHECK(!nobody && Code(nobody.Place(StagePlace())) == Error::Denied && Code(nobody.Animate(StageAnimation(0))) == Error::Denied &&
          Code(nobody.Remove()) == Error::Denied && !nobody.Camera() && !nobody.Point(1) && !nobody.Length(4) && !nobody.HasPart(26));

    fake::g_services.push_back({ WXL_STAGES_API_NAME, WXL_STAGES_API_VERSION, &g_stages });
    CHECK(stages && stages->Table() == &g_stages);
    const auto shop = stages->Open(frame);
    CHECK(shop && shop->Id() == 5 && g_said == "open 3 0");
    CHECK(shop->SetCamera(StageCamera::From(1, 2, 3).To(4, 5, 6).Roll(0.1f).FieldOfView(1.5f).Clip(0.5f, 50)) && g_said == "camera 5 0");
    CHECK(g_camera.structSize == sizeof g_camera && g_camera.x == 1 && g_camera.y == 2 && g_camera.z == 3 && g_camera.targetX == 4 &&
          g_camera.targetY == 5 && g_camera.targetZ == 6 && g_camera.roll == 0.1f && g_camera.fieldOfView == 1.5f &&
          g_camera.nearClip == 0.5f && g_camera.farClip == 50);

    // What is put there: one of the four, the others at 0.
    const auto body = shop->Add(ModelToAdd(49u));
    CHECK(body && body->Id() == 9 && g_said == "add 5 0" && g_add.structSize == sizeof g_add && g_add.display == 49 && !g_add.file &&
          !g_add.fileId && !g_add.outfit && !g_add.reserved);
    const ModelOutfit worn(50, 1, 0, 1);
    CHECK(shop->Add(ModelToAdd(worn)) && g_add.display == 50 && g_add.outfit == &worn && !g_add.file && !g_add.fileId);
    CHECK(shop->Add(ModelToAdd("a.m2")) && !std::strcmp(g_add.file, "a.m2") && !g_add.display && !g_add.fileId && !g_add.outfit);
    CHECK(shop->Add(ModelToAdd::File(567)) && g_add.fileId == 567 && !g_add.file && !g_add.display && !g_add.outfit);

    CHECK(body->Place(StagePlace(1, 2, 3).Turn(4, 5, 6).Scale(2).Alpha(0.5f).Hide()) && g_said == "place 9 0");
    CHECK(g_place.structSize == sizeof g_place && g_place.x == 1 && g_place.y == 2 && g_place.z == 3 && g_place.yaw == 4 &&
          g_place.pitch == 5 && g_place.roll == 6 && g_place.scale == 2 && g_place.alpha == 0.5f && g_place.flags == WXL_STAGE_HIDDEN &&
          !g_place.parent && !g_place.point && !g_place.reserved);
    CHECK(body->Place(StagePlace::On(StageModel(&g_stages, 8), 1).At(7, 0, 0)) && g_place.parent == 8 && g_place.point == 1 &&
          g_place.x == 7 && g_place.scale == 1 && g_place.alpha == 1 && !g_place.flags);

    CHECK(body->Animate(StageAnimation(4)) && g_said == "animate 9 0" && g_animate.structSize == sizeof g_animate &&
          g_animate.animation == 4 && g_animate.variation == -1 && g_animate.keyBone == -1 && !g_animate.start && g_animate.speed == 1 &&
          !g_animate.flags);
    CHECK(body->Animate(StageAnimation(4).Variation(2).Part(26).From(100).Speed(0.5f).Blend().Once()) && g_animate.variation == 2 &&
          g_animate.keyBone == 26 && g_animate.start == 100 && g_animate.speed == 0.5f &&
          g_animate.flags == (WXL_STAGE_BLEND | WXL_STAGE_ONCE));
    CHECK(body->Animate(StageAnimation(4).HoldAt(300)) && g_animate.start == 300 && g_animate.speed == 0);
    CHECK(body->Animate(StageAnimation::GiveBack(26)) && g_animate.animation == -1 && g_animate.keyBone == 26);

    CHECK(body->Camera(1) && body->Camera(1)->x == 7 && !body->Camera() && body->Point(1) && body->Point(1)->upZ == 1 && !body->Point(2));
    CHECK(body->Length(4, 1) == 801u && body->Length(4) == 799u && !body->Length(5) && body->HasPart(26) && !body->HasPart(1));

    // The models of the client, and clothes.
    const auto character = shop->ClientModel(StageBody::Character);
    CHECK(character && character->Id() == 22 && g_said == "client 5 2" && shop->ClientModel(StageBody::Background)->Id() == 21);
    CHECK(character->Wear(StageClothes().Item(WXL_OUTFIT_CHEST, 7).Item(11, 8).Weapon(WXL_STAGE_OFF_HAND, 9, 14).Weapon(3, 1, 1)) &&
          g_said == "wear 22 1" && g_clothes.structSize == sizeof g_clothes && g_clothes.items[WXL_OUTFIT_CHEST] == 7 &&
          !g_clothes.items[0] && !g_clothes.items[10] && !g_clothes.weapons[0].display && g_clothes.weapons[1].display == 9 &&
          g_clothes.weapons[1].inventoryType == 14 && !g_clothes.weapons[2].display && !g_clothes.weapons[2].inventoryType);
    CHECK(character->WearOwn() && g_said == "wear 22 0");
    // A table that ends before them.
    g_stages.structSize = offsetof(WXL_StagesApi, Wear), g_said.clear();
    CHECK(Code(shop->ClientModel(StageBody::Character)) == Error::Unsupported &&
          Code(character->Wear(StageClothes())) == Error::Unsupported && Code(character->WearOwn()) == Error::Unsupported &&
          g_said.empty() && Code(nobody.WearOwn()) == Error::Denied && Code(closed.ClientModel(StageBody::Character)) == Error::Denied);
    g_stages.structSize = sizeof g_stages;

    // The blur: one, several, a list of numbers, none.
    CHECK(stages->CanBlur() && !none.CanBlur() && Code(closed.Blur(0.01f, *body)) == Error::Denied && Code(closed.Unblur()) == Error::Denied);
    CHECK(shop->Blur(0.01f, *body) && g_said == "blur 5 1" && g_behind == std::vector<WXL_StageModel>{ 9 } && g_strength == 0.01f);
    const std::vector<WXL_StageModel> both = { 9, 22 }, listed = { 7, 8, 9 };
    CHECK(shop->Blur(0.5f, *body, *character) && g_said == "blur 5 2" && g_behind == both && g_strength == 0.5f);
    CHECK(shop->Blur(2, listed) && g_said == "blur 5 3" && g_behind == listed && g_strength == 2);
    CHECK(shop->Unblur() && g_said == "blur 5 0" && g_behind.empty() && g_strength == 0);
    // A table that ends before it: that of an older core, or of a client that has it not.
    g_stages.structSize = offsetof(WXL_StagesApi, SetBlur), g_said.clear();
    CHECK(!stages->CanBlur() && Code(shop->Blur(0.01f, *body)) == Error::Unsupported && Code(shop->Blur(1, listed)) == Error::Unsupported &&
          Code(shop->Unblur()) == Error::Unsupported && Code(closed.Unblur()) == Error::Denied && g_said.empty() &&
          shop->ClientModel(StageBody::Character));
    g_stages.structSize = sizeof g_stages;

    CHECK(stages->OnTold(note) && g_told);
    g_told(nullptr, 9, WXL_STAGE_ENDED, 26);
    CHECK(g_heard == *body && g_notice.Ended() && !g_notice.Ready() && !g_notice.Never() && g_notice.keyBone == 26 && g_heard.HasPart(26));
    g_told(nullptr, 10, WXL_STAGE_READY, -1);
    CHECK(!(g_heard == *body) && g_notice.Ready());

    CHECK(body->Remove() && g_said == "remove 9 0" && body->Remove(true) && g_said == "remove 9 1" && shop->Close() &&
          g_said == "close 5 0");

    g_answer = WXL_E_DENIED;
    CHECK(Code(stages->Open(frame)) == Error::Denied && Code(shop->Add(ModelToAdd(1u))) == Error::Denied &&
          Code(shop->Close()) == Error::Denied && Code(body->Remove()) == Error::Denied &&
          Code(shop->ClientModel(StageBody::Character)) == Error::Denied && Code(body->WearOwn()) == Error::Denied &&
          Code(shop->Blur(0.01f, *body)) == Error::Denied && Code(shop->Unblur()) == Error::Denied &&
          Code(stages->OnTold(note)) == Error::Denied);

    std::printf("stages-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
