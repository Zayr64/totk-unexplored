#pragma once

#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <switch.h>

#include "Graphics/Font.h"
#include "Localization.h"
#include "ObjectTypes.h"
#include "PlaceLayer.h"

class Legend;
class Dialog;
class LineRenderer;
class ObjectInfo;

// The map: one of its three layers at a time, with what is missing there.
namespace Map
{
    bool Init();
    void Destroy();
    void Update();
    void Render();

    // Reads the save and shows its progress, or opens the notice of why there is none.
    void ReadSave(bool chooseProfile);
    // Reads the running game again (or its save, when it was closed since), with the map where it is.
    void Sync();
    bool CanSync(); // a game is open, and the map does not show the places of another section
    // recenter: move the map to where Link is, in his layer.
    void UpdateMapObjects(bool recenter);

    // Another layer: the card open and the glide to it belong to the last one.
    void SetLayer(Data::Layer layer);

    bool OpenNearestObject(const glm::vec2& mapPosition);
    void FocusNearestToCenter(); // the missing object nearest to the screen center
    void StepStack(int step);    // +1/-1 through the icons over the one whose card is open
    void MarkSelectedObjectFound();
    void CloseInfoPanels();
    // The places where a piece of armor can be got now, nearest to Link first. B on them goes back to where the map was,
    // and to the section that asked: TakeTripBack, true once.
    void ShowArmor(int piece);
    // The places of a material or of enemies, over the map without its own icons. `setHint`: what ZL and ZR change.
    void ShowPlaces(std::vector<PlaceLayer::Set> sets, int first, Localization::Text setHint);
    bool TakeTripBack();

    // Where the progress shown comes from ("Save (dot) 24/11 16:11", "Save copy (dot) 24/11 16:11").
    std::string SourceText(glm::vec3& dotColor, bool& hasDot, bool brief = false);
    // "1 of 3" while the open card is one of several icons over each other; empty otherwise.
    std::string StackRankText();
    // Which of the icons of its type an object has now.
    int LookOf(int object);
    // Found only because the user marked it (the save shown is a copy).
    bool IsManuallyMarked(int object);
    bool NoticeOpen();

    // The map is drawn shifted to the right while the legend or a card covers the left of the screen.
    glm::vec2 MapToScreen(const glm::vec2& mapPosition);
    glm::vec2 ScreenToMap(const glm::vec2& screenPosition);
    bool IsInView(glm::vec2 position, float margin);

    // The map itself, in its units: 1 is 4 m of the game's world.
    constexpr float HalfWidth = 1500.0f;
    constexpr float HalfHeight = 1250.0f;
    constexpr float MinZoom = 0.2f;
    constexpr float MaxZoom = 10.0f;

    constexpr float m_DefaultZoom = 0.25f;
    constexpr float m_CameraWidth = 1280.0f;
    constexpr float m_CameraHeight = 720.0f;

    extern Font m_Font;
    extern PadState* m_Pad;

    extern float m_Zoom;
    extern float m_ViewShift; // pixels
    extern glm::mat4 m_ProjectionMatrix;
    extern glm::mat4 m_ViewMatrix;
    extern glm::vec2 m_CameraPosition;

    extern Data::Layer m_Layer;
    extern bool m_HeroPath; // drawn
    extern bool m_HasSections; // others than the map, for L and R
    extern std::vector<bool> m_Found; // of each of Data::Objects(), by the save or by the user

    extern Legend* m_Legend;
    extern ObjectInfo* m_ObjectInfo;
    extern Dialog* m_Notice;
}
