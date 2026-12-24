#include "Map.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>

#include "AimList.h"
#include "App.h"
#include "Armor.h"
#include "Chests.h"
#include "Data.h"
#include "Dialog.h"
#include "Extras.h"
#include "Graphics/LineRenderer.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Graphics/Texture2D.h"
#include "IconScale.h"
#include "ItemIcons.h"
#include "LayerBar.h"
#include "LayerImage.h"
#include "Legend.h"
#include "Localization.h"
#include "Log.h"
#include "ManualProgress.h"
#include "MapHd.h"
#include "MapIcons.h"
#include "ObjectInfo.h"
#include "ObjectState.h"
#include "PlaceCard.h"
#include "Regions.h"
#include "SavefileIO.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"
#include "Ui.h"

using Label = Localization::Text;

namespace
{
    constexpr float MapScale = 0.25f; // of the game's world
    constexpr float IconHeight = 56.0f; // of the icons, in the pixels IconScale counts in
    // Icons closer than this on the screen, in the same pixels, cover each other.
    constexpr float StackDistance = 40.0f;
    // A opens the nearest icon within this of the aim, in pixels of the screen.
    constexpr float AimRadius = 60.0f;
    // The dot where the way of a Korok starts shows from this zoom on: farther out the map is full of icons.
    constexpr float StartZoom = 0.45f;

    TexturedQuad s_PlayerMarker; // where Link is
    TexturedQuad s_Crosshair;    // the aim, in the middle of the screen
    MapIcons s_Icons[Data::TypeCount][Data::MostLooks];
    LineRenderer* s_Paths = nullptr;
    LineRenderer* s_HeroPath = nullptr;

    std::vector<glm::vec2> s_Positions; // of each of Data::Objects(), on the map
    std::vector<int> s_RegionOf; // of each object, in Regions::All(); -1: none
    std::vector<int> s_Looks;           // which icon each one has
    std::vector<bool> s_Pending;        // found, but still shown: a shrine with a chest left

    // The icons drawn over the one A opened, that one first. Left/Right on its card go through them.
    std::vector<int> s_Stack;
    int s_StackRank = 0;

    // How the map was before the places of another section were shown over it, and whether B went back to it
    struct
    {
        glm::vec2 camera;
        float zoom;
        Data::Layer layer;
        bool back = false;
    } s_Trip;
    Label s_SetHint = Label::HintSource; // what ZL and ZR change over the places of a section

    glm::vec2 s_Target(0.0f); // where the camera glides to
    bool s_HasTarget = false;
    int s_DpadHeldFrames = 0;
    int s_PrevTouchCount = 0;
    glm::vec2 s_PrevTouch(0.0f);
    bool s_IsDragging = false;

    glm::vec2 OnMap(const Data::Point& point)
    {
        return glm::vec2(point.x, -point.z) * MapScale;
    }

    bool HasPlayerPosition()
    {
        return SavefileIO::CurrentState.loadedSavefile && SavefileIO::CurrentState.hasPlayerPosition;
    }

    glm::vec2 PlayerMapPosition()
    {
        return glm::vec2(SavefileIO::CurrentState.playerX, -SavefileIO::CurrentState.playerZ) * MapScale;
    }

    Data::Layer PlayerLayer()
    {
        return SavefileIO::CurrentState.playerLayer;
    }

    // The legend or a card covers the left of the screen.
    bool LeftPanelOpen()
    {
        return Map::m_Legend->m_IsOpen || Map::m_ObjectInfo->IsOpen() || PlaceCard::IsOpen();
    }

    float LeftPanelWidth()
    {
        return Map::m_Legend->m_IsOpen ? Map::m_Legend->Width() : LeftPanelOpen() ? Ui::PanelWidth : 0.0f;
    }

    void UpdateViewMatrix()
    {
        Map::m_ViewMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(Map::m_ViewShift, 0.0f, 0.0f));
        Map::m_ViewMatrix = glm::scale(Map::m_ViewMatrix, glm::vec3(Map::m_Zoom, Map::m_Zoom, 0.0f));
        Map::m_ViewMatrix = glm::translate(Map::m_ViewMatrix, glm::vec3(-Map::m_CameraPosition, 1.0f));
    }

    void ClampCamera()
    {
        Map::m_CameraPosition.x = std::max(-Map::HalfWidth, std::min(Map::HalfWidth, Map::m_CameraPosition.x));
        Map::m_CameraPosition.y = std::max(-Map::HalfHeight, std::min(Map::HalfHeight, Map::m_CameraPosition.y));
        Map::m_Zoom = std::max(Map::MinZoom, std::min(Map::MaxZoom, Map::m_Zoom));
    }

    void GlideTo(const glm::vec2& position)
    {
        s_Target = position;
        s_HasTarget = true;
    }

    void GlideToLink()
    {
        Map::SetLayer(PlayerLayer());
        GlideTo(PlayerMapPosition());
    }

    ManualProgress::Context ProgressContext()
    {
        ManualProgress::Context context;
        context.profileId1 = SavefileIO::CurrentState.accountUid1;
        context.profileId2 = SavefileIO::CurrentState.accountUid2;
        return context;
    }

    // The running game and a save read with it closed are the truth. The copy of a save may be old: only then the marks made
    // by hand count.
    bool ShowsCopy()
    {
        return SavefileIO::CurrentState.gameIsRunning && !SavefileIO::CurrentState.live;
    }

    bool CanMarkByHand()
    {
        return ShowsCopy() && ManualProgress::CanPersist();
    }

    // Not a quest, which has more than one state
    bool CanMark(int object)
    {
        const Data::ObjectType type = Data::Objects()[object].type;
        return CanMarkByHand() && !Map::m_Found[object] && type != Data::ObjectType::Quest && type != Data::ObjectType::ActiveQuest;
    }

    // Among what the map draws now: of this layer, of a type the legend shows, still missing.
    bool Shown(int object)
    {
        const Data::Object& data = Data::Objects()[object];
        return data.layer == Map::m_Layer && Map::m_Legend->Shows(data.type) &&
               (!Map::m_Found[object] || s_Pending[object]);
    }

    // The one shown nearest to a map position, no farther than `radius`. -1 for none.
    int NearestShown(const glm::vec2& position, float radius)
    {
        int best = -1;
        float bestDistance = radius * radius;
        for (int i = 0; i < static_cast<int>(s_Positions.size()); ++i)
        {
            if (!Shown(i))
                continue;
            const glm::vec2 delta = s_Positions[i] - position;
            const float distance = glm::dot(delta, delta);
            if (distance < bestDistance || (best < 0 && distance <= bestDistance))
            {
                best = i;
                bestDistance = distance;
            }
        }
        return best;
    }

    // An object shown and the others that its icon covers or that cover it, nearest first.
    std::vector<int> StackAt(int object)
    {
        const float radius = IconScale::ForZoom(Map::m_Zoom) * StackDistance;
        std::vector<std::pair<float, int>> near;
        for (int i = 0; i < static_cast<int>(s_Positions.size()); ++i)
        {
            const float distance = glm::distance(s_Positions[i], s_Positions[object]);
            if (i != object && distance <= radius && Shown(i))
                near.push_back({distance, i});
        }
        std::stable_sort(near.begin(), near.end(),
                         [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first < b.first; });
        std::vector<int> stack(1, object);
        for (const auto& item : near)
            stack.push_back(item.second);
        return stack;
    }

    // The map glides to the place its card shows
    void GoToPlace()
    {
        const PlaceCard::Place& place = PlaceCard::Current();
        Map::SetLayer(place.layer);
        GlideTo(place.position);
    }

    // The map glides to the mark of the places shown; of others than before, from near enough to see what is around
    void GoToMark(bool others)
    {
        if (others)
            Map::m_Zoom = std::max(2.8f, std::min(6.0f, Map::m_Zoom));
        PlaceLayer::Prepare();
        Map::SetLayer(PlaceLayer::TargetLayer());
        GlideTo(PlaceLayer::Target());
    }

    // Another section shows places on the map: how it was, for B, unless it is already away from there
    void BeginTrip()
    {
        if (!PlaceCard::IsOpen() && !PlaceLayer::IsOpen())
            s_Trip = {Map::m_CameraPosition, Map::m_Zoom, Map::m_Layer, false};
        PlaceLayer::Close();
        Map::CloseInfoPanels();
    }

    void EndTrip()
    {
        PlaceLayer::Close();
        Map::CloseInfoPanels();
        Map::SetLayer(s_Trip.layer);
        Map::m_CameraPosition = s_Trip.camera;
        Map::m_Zoom = s_Trip.zoom;
        s_HasTarget = false;
        s_Trip.back = true;
    }

    // The buttons over the places of a section. True for those it takes from the map.
    bool UpdatePlaces(u64 pressed)
    {
        if (pressed & HidNpadButton_B)
            EndTrip();
        else if (pressed & HidNpadButton_X)
            PlaceLayer::Close(); // the whole map, where it is
        else if ((pressed & (HidNpadButton_ZL | HidNpadButton_ZR)) && PlaceLayer::SetCount() > 1)
        {
            PlaceLayer::StepSet(pressed & HidNpadButton_ZR ? 1 : -1);
            GoToMark(true);
        }
        else if ((pressed & (HidNpadButton_Up | HidNpadButton_Down)) && PlaceLayer::HasOtherLayers())
        {
            PlaceLayer::StepLayer(pressed & HidNpadButton_Up ? 1 : -1);
            GoToMark(true);
        }
        else if (pressed & (HidNpadButton_A | HidNpadButton_Right | HidNpadButton_Left))
        {
            PlaceLayer::StepStop(pressed & HidNpadButton_Left ? -1 : 1);
            GoToMark(false);
        }
        else
            return false;
        return true;
    }

    void OpenObject(int object)
    {
        Map::CloseInfoPanels();
        Map::m_ObjectInfo->Open(object);
    }

    bool StackShown()
    {
        return s_Stack.size() > 1 && Map::m_ObjectInfo->IsOpen() && s_Stack[s_StackRank] == Map::m_ObjectInfo->Object();
    }

    // The way of a Korok: from the friend to carry, or the start of a race, to its end; or from flower to flower.
    void RenderPaths()
    {
        const float width = Map::m_Zoom >= 3.0f ? 0.75f : 2.0f / Map::m_Zoom;
        const std::vector<Data::Object>& objects = Data::Objects();
        for (int i = 0; i < static_cast<int>(objects.size()); ++i)
        {
            const std::vector<Data::Point>& path = objects[i].path;
            if (path.size() < 2 || !Shown(i))
                continue;
            if (path.size() == 2 && Map::m_Zoom >= StartZoom && Map::IsInView(OnMap(path[0]), 0.0f))
                Ui::Shapes().AddCircle(Map::MapToScreen(OnMap(path[0])), 3.5f, glm::vec4(1.0f)); // where it starts
            for (size_t p = 1; p < path.size(); ++p)
            {
                if (s_Paths->IsFull())
                    s_Paths->RenderLines(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
                s_Paths->AddSegment(OnMap(path[p - 1]), OnMap(path[p]), width, glm::vec4(1.0f));
            }
        }
        s_Paths->RenderLines(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
        Ui::FlushShapes(Map::m_ProjectionMatrix);
    }

    // The region under the aim and how many of those the map shows are in it, in the corner the panels leave free
    void DrawRegion()
    {
        const glm::vec2 aim = Map::m_CameraPosition / MapScale;
        const int region = Regions::At(aim.x, -aim.y);
        if (region < 0)
            return;
        std::string text = Regions::All()[region].name;
        int missing = 0;
        bool any = false; // with every type of the layer switched off there is nothing to count
        const std::vector<Data::Object>& objects = Data::Objects();
        for (int i = 0; i < static_cast<int>(objects.size()); ++i)
        {
            any = any || (objects[i].layer == Map::m_Layer && Map::m_Legend->Shows(objects[i].type));
            missing += s_RegionOf[i] == region && Shown(i);
        }
        if (any)
            text += "  \xC2\xB7  " + std::to_string(missing) + " " + Localization::Get(Label::RegionMissing);
        const float left = Ui::Left() + (LeftPanelOpen() ? LeftPanelWidth() + 16.0f : 20.0f);
        Ui::Chip(text, left, Ui::Top() - 14.0f, false);
    }

    // A line of one width on the screen at every zoom, over the map and under the icons. Points closer than a pixel and a
    // half to the last one drawn are skipped (there can be 153,600), and only the stretches in the view are drawn.
    void RenderHeroPath()
    {
        const glm::vec4 color(0.34f, 1.0f, 0.71f, 0.85f);
        const float width = 2.5f / Map::m_Zoom, step = 1.5f / Map::m_Zoom, margin = 4.0f / Map::m_Zoom;
        const auto at = [](const HeroPath::Point& point) { return glm::vec2(point.x, -point.z) * MapScale; };
        for (const HeroPath::Segment& segment : SavefileIO::CurrentState.path->segments)
        {
            if (segment.layer != Map::m_Layer)
                continue;
            glm::vec2 last = at(segment.points[0]);
            for (size_t i = 1; i < segment.points.size(); ++i)
            {
                const glm::vec2 point = at(segment.points[i]);
                if (i + 1 < segment.points.size() && glm::distance(point, last) < step)
                    continue;
                if (Map::IsInView(last, margin) || Map::IsInView(point, margin))
                {
                    if (s_HeroPath->IsFull())
                        s_HeroPath->RenderLines(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
                    s_HeroPath->AddSegment(last, point, width, color);
                }
                last = point;
            }
        }
        s_HeroPath->RenderLines(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
    }

    void RenderIcons()
    {
        for (MapIcons(&looks)[Data::MostLooks] : s_Icons)
            for (MapIcons& icons : looks)
                icons.Clear();
        const float scale = IconScale::ForZoom(Map::m_Zoom);
        for (int i = 0; i < static_cast<int>(s_Positions.size()); ++i)
            if (Shown(i) && Map::IsInView(s_Positions[i], IconHeight * scale))
                s_Icons[static_cast<int>(Data::Objects()[i].type)][s_Looks[i]].Add(s_Positions[i], scale * IconHeight);
        for (const Data::ObjectType type : Data::DrawOrder())
            for (int look = Data::LooksOf(type) - 1; look >= 0; --look)
                s_Icons[static_cast<int>(type)][look].Render(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
    }

    void RenderPlayer()
    {
        if (!HasPlayerPosition() || !s_PlayerMarker.m_Texture)
            return;
        s_PlayerMarker.m_Position = Map::MapToScreen(PlayerMapPosition());
        // Over or under the layer shown: faint
        s_PlayerMarker.m_Tint = glm::vec4(1.0f, 1.0f, 1.0f, PlayerLayer() == Map::m_Layer ? 1.0f : 0.4f);
        s_PlayerMarker.Render();
    }

    void RenderSelectedObjectHighlight()
    {
        if (!Map::m_ObjectInfo->IsOpen())
            return;
        const glm::vec2 position = s_Positions[Map::m_ObjectInfo->Object()];
        if (!Map::IsInView(position, 30.0f))
            return;
        const glm::vec2 center = Map::MapToScreen(position);
#ifdef COMPANION_LOG_CARDS
        const float pulse = 0.0f; // still, for the simulator to compare pictures
#else
        const float pulse = std::sin(static_cast<float>(Ui::Frame()) * 0.09f);
#endif
        const float radius = 23.0f + pulse * 3.0f;
        Ui::Shapes().AddRing(center, radius + 2.0f, radius + 7.0f, glm::vec4(Ui::Colors::Accent, 0.22f));
        Ui::Shapes().AddRing(center, radius - 1.5f, radius + 1.5f, glm::vec4(Ui::Colors::Accent, 1.0f));
        Ui::FlushShapes(Map::m_ProjectionMatrix); // on the map, which the zoom of the interface does not change
    }

    // What each button does right now, for the bar at the bottom. `context` goes on its left.
    void BuildHints(std::vector<Ui::Hint>& hints, std::string& context)
    {
        // The hints with the lowest `keep` go first when there is no room for all: A and B stay the longest.
        const auto add = [&](const char* buttons, Label label, int keep = 1)
        {
            hints.push_back({buttons, Localization::Get(label), keep});
        };

        if (Map::NoticeOpen())
        {
            add("A", Map::m_Notice->Action(), 2);
            add("+", Label::HintExit);
            return;
        }
        if (!SavefileIO::CurrentState.loadedSavefile)
        {
            add("+", Label::HintExit);
            return;
        }

        if (Map::m_Legend->m_IsOpen)
        {
            add("Up/Down", Label::HintMove, 0);
            add("A", Label::HintShowHide, 2);
            add("ZL", Label::HintLayer);
            if (HasPlayerPosition())
                add("Y", Label::HintLink);
            add("B X", Label::HintClose, 2);
        }
        else if (PlaceLayer::IsOpen())
        {
            if (PlaceLayer::StopCount() > 1)
                add("A", Label::HintNext, 2);
            if (PlaceLayer::SetCount() > 1)
                add("ZL ZR", s_SetHint, 2);
            if (PlaceLayer::HasOtherLayers())
                add("Up/Down", Label::HintLayer);
            if (HasPlayerPosition())
                add("Y", Label::HintLink);
            add("B", Label::HintBack, 2);
            add("X", Label::HintWholeMap);
        }
        else if (PlaceCard::IsOpen())
        {
            if (PlaceCard::Count() > 1)
                add("Left/Right", Label::HintOtherPlaces);
            add("B", Label::HintBack, 2);
            add("X", Label::HintLegend);
        }
        else if (Map::m_ObjectInfo->IsOpen())
        {
            if (CanMark(Map::m_ObjectInfo->Object()))
                add("Y", Label::HintMarkFound);
            if (StackShown())
                add("Left/Right", Label::HintOthersHere);
            add("ZL", Label::HintLayer);
            add("B", Label::HintBack, 2);
            add("X", Label::HintLegend);
        }
        else
        {
            // The object under the aim, which A opens
            const int aimed = NearestShown(Map::m_CameraPosition, AimRadius / Map::m_Zoom);
            if (aimed >= 0)
                context = ObjectInfo::NameOf(aimed);
            add("A", aimed >= 0 ? Label::HintOpen : Label::HintNearestMissing, 2);
            add("ZL", Label::HintLayer);
            if (HasPlayerPosition())
                add("Y", Label::HintLink);
            add("ZR", Label::HintHeroPath);
            add("X", Label::HintLegend);
            if (Map::m_HasSections)
                add("L R", Label::HintSection);
        }
        if (Map::CanSync() && !PlaceCard::IsOpen() && !PlaceLayer::IsOpen())
            add("-", Label::HintSync);
        add("LS", Label::HintResetZoom, 0);
        add("+", Label::HintExit);
    }

    void DrawHud()
    {
        if (SavefileIO::CurrentState.loadedSavefile && !Map::NoticeOpen())
        {
            LayerBar::Render(Map::m_Layer);
            if (PlaceLayer::IsOpen())
                PlaceLayer::RenderPanel(Map::m_Layer);
            else
                DrawRegion();
            const int aimed = LeftPanelOpen() || PlaceLayer::IsOpen() ? -1 : NearestShown(Map::m_CameraPosition, AimRadius / Map::m_Zoom);
            if (aimed >= 0)
                AimList::Render(StackAt(aimed));
        }

        Ui::DrawToast();

        std::vector<Ui::Hint> hints;
        std::string context;
        BuildHints(hints, context);
        Ui::Footer(hints, context);
    }

#ifdef COMPANION_LOG_CARDS
    // The simulator only: every card, missing and done, drawn into a frame and thrown away: how tall it is, against the
    // room it has. The texts wider than their place print a line of their own (Ui.cpp, Legend.cpp).
    void MeasureCards()
    {
        printf("CARDROOM\t%.1f\n", Ui::Top() - Ui::CardContentLimit());
        const std::vector<bool> found = Map::m_Found;
        for (int i = 0; i < static_cast<int>(found.size()); ++i)
            for (const bool done : {false, true})
            {
                Map::m_Found[i] = done;
                Map::m_ObjectInfo->Open(i);
                Map::m_ObjectInfo->Render();
                printf("CARD\t%d\t%d\t%.1f\t%s\n", static_cast<int>(Data::Objects()[i].type), done,
                       Ui::Top() - Map::m_ObjectInfo->m_LastBottom, ObjectInfo::NameOf(i).c_str());
                Map::m_Font.BeginBatch();
            }
        Map::m_ObjectInfo->Close();
        Map::m_Found = found;
        fflush(stdout);
    }
#endif
}

bool Map::Init()
{
    Log("MAP: initialization begin");
    std::string error;
    if (!Data::Load("romfs:/map_data.json", error))
    {
        Log("MAP: map_data.json: " + error);
        return false;
    }
    std::vector<std::string> notes;
    Extras::Load(APP_FOLDER, notes);
    for (const std::string& note : notes)
        Log("MAP: " + note);
    const std::vector<Data::Object>& objects = Data::Objects();
    Log("MAP: objects:", static_cast<int>(objects.size()));
    s_Positions.clear();
    s_RegionOf.clear();
    int counts[Data::TypeCount] = {};
    for (const Data::Object& object : objects)
    {
        s_Positions.push_back(OnMap(object.position));
        s_RegionOf.push_back(Regions::At(object.position.x, object.position.z));
        ++counts[static_cast<int>(object.type)];
    }
    m_Found.assign(objects.size(), false);
    s_Looks.assign(objects.size(), 0);
    s_Pending.assign(objects.size(), false);

    m_ProjectionMatrix = glm::ortho(-m_CameraWidth / 2, m_CameraWidth / 2, -m_CameraHeight / 2, m_CameraHeight / 2, -1.0f, 1.0f);

    MapHd::Init();

    // The console's own font
    if (m_Font.LoadSystem() != 1)
    {
        Log("MAP: font initialization failed");
        return false;
    }
    m_Font.m_ViewMatrix = &m_ViewMatrix;

    s_Paths = new LineRenderer();
    s_HeroPath = new LineRenderer(4096);
    Ui::Init();
    // The font only draws the interface: on its virtual screen (Ui::Zoom).
    m_Font.m_ProjectionMatrix = Ui::Projection();

    m_ObjectInfo = new ObjectInfo();
    m_Legend = new Legend();
    m_Notice = new Dialog();
    LayerBar::Init();

    s_PlayerMarker.Create("romfs:/icons/player.png");
    s_PlayerMarker.m_Scale = 0.5f;
    s_PlayerMarker.m_ProjectionMatrix = &m_ProjectionMatrix;
    s_Crosshair.Create("romfs:/icons/crosshair.png");
    s_Crosshair.m_Scale = 0.5f;
    s_Crosshair.m_ProjectionMatrix = &m_ProjectionMatrix;

    for (int type = 0; type < Data::TypeCount; ++type)
        for (int look = 0; look < Data::LooksOf(static_cast<Data::ObjectType>(type)); ++look)
            s_Icons[type][look].Init(Data::IconOf(static_cast<Data::ObjectType>(type), look), std::max(1, counts[type]));

    Log("MAP: initialization complete");
    return true;
}

void Map::Destroy()
{
    delete m_Legend;
    m_Legend = nullptr;
    delete m_ObjectInfo;
    m_ObjectInfo = nullptr;
    delete m_Notice;
    m_Notice = nullptr;
    delete s_Paths;
    s_Paths = nullptr;
    delete s_HeroPath;
    s_HeroPath = nullptr;
    PlaceCard::Close();
    PlaceLayer::Close();
    AimList::Destroy();
    LayerBar::Destroy();
    for (MapIcons(&looks)[Data::MostLooks] : s_Icons)
        for (MapIcons& icons : looks)
            icons.Destroy();
    MapIcons::DestroyShader();
    Ui::Destroy();

    m_Font.Destroy();
    MapHd::Destroy();
    LayerImage::Destroy();
    s_PlayerMarker.Destroy();
    s_Crosshair.Destroy();
}

void Map::ReadSave(bool chooseProfile)
{
    using SavefileIO::LoadResult;
    switch (SavefileIO::LoadGamesave(chooseProfile))
    {
    case LoadResult::Loaded:
        m_Notice->Close();
        UpdateMapObjects(true);
        if (ShowsCopy())
            Ui::Toast(Localization::Get(Label::ToastNotLive) + ": " + SavefileIO::CurrentState.liveMessage, true);
        else if (SavefileIO::CurrentState.newerUnread)
            Ui::Toast(Localization::Get(Label::ToastNewerUnread), true);
        break;
    case LoadResult::NoSave: m_Notice->Open(Dialog::Reason::NoSave); break;
    case LoadResult::Damaged: m_Notice->Open(Dialog::Reason::Damaged); break;
    case LoadResult::NoProfile: m_Notice->Open(Dialog::Reason::NoProfile); break;
    case LoadResult::ProfileError: m_Notice->Open(Dialog::Reason::ProfileError); break;
    case LoadResult::GameRunning: m_Notice->Open(Dialog::Reason::GameRunning); break;
    }
}

bool Map::CanSync()
{
    return SavefileIO::CurrentState.loadedSavefile && SavefileIO::CurrentState.gameIsRunning && !NoticeOpen();
}

void Map::Sync()
{
    if (!CanSync())
        return;
    // Places another section asked for are those of the progress before
    if (PlaceCard::IsOpen() || PlaceLayer::IsOpen())
        EndTrip();
    s_Trip.back = false;

    const std::vector<bool> before = SavefileIO::CurrentState.found;
    const bool loaded = SavefileIO::LoadGamesave(false) == SavefileIO::LoadResult::Loaded;
    if (loaded)
        UpdateMapObjects(false);
    // The marker of a quest that went on is not there any more
    const int open = m_ObjectInfo->IsOpen() ? m_ObjectInfo->Object() : -1;
    if (open >= 0 && m_Found[open] && Data::Objects()[open].type == Data::ObjectType::ActiveQuest)
        m_ObjectInfo->Close();

    if (!loaded || ShowsCopy())
    {
        Ui::Toast(Localization::Get(Label::ToastNotLive) + ": " + SavefileIO::CurrentState.liveMessage, true);
        return;
    }
    int added = 0;
    for (size_t i = 0; i < before.size(); ++i)
        added += Data::Objects()[i].type != Data::ObjectType::ActiveQuest && SavefileIO::CurrentState.found[i] && !before[i];
    Ui::Toast(added > 0 ? Localization::Get(Label::ToastSynced) + ": " + std::to_string(added) + " " + Localization::Get(Label::NewSince)
                        : Localization::Get(Label::ToastNoChange));
}

void Map::UpdateMapObjects(bool recenter)
{
    const std::vector<Data::Object>& objects = Data::Objects();
    const ManualProgress::Context context = ProgressContext();
    bool marksChanged = false;
    for (size_t i = 0; i < objects.size(); ++i)
    {
        m_Found[i] = SavefileIO::CurrentState.found[i];
        s_Looks[i] = ObjectState::LookOf(objects[i], *SavefileIO::CurrentState.save);
        s_Pending[i] = ObjectState::IsPending(objects[i], *SavefileIO::CurrentState.save);
        if (ShowsCopy())
            m_Found[i] = m_Found[i] || ManualProgress::IsMarkedFound(context, objects[i].type, objects[i].Key());
        else if (m_Found[i] && !SavefileIO::CurrentState.live) // the save has it now: the mark made by hand is no longer needed
            marksChanged = ManualProgress::ConfirmFromSave(context, objects[i].type, objects[i].Key()) || marksChanged;
    }
    if (marksChanged)
        ManualProgress::Flush();

    if (recenter && HasPlayerPosition())
    {
        SetLayer(PlayerLayer());
        m_CameraPosition = PlayerMapPosition();
        s_HasTarget = false;
    }
}

void Map::SetLayer(Data::Layer layer)
{
    if (layer == m_Layer)
        return;
    m_Layer = layer;
    m_ObjectInfo->Close();
    s_HasTarget = false;
    m_Legend->SetLayer(layer);
}

void Map::Update()
{
    if (m_Pad == nullptr)
        return;
    u64 pressed = padGetButtonsDown(m_Pad);
    const bool loaded = SavefileIO::CurrentState.loadedSavefile;
    // The notice takes the buttons: nothing moves behind it.
    const bool notice = NoticeOpen();
    const bool places = PlaceLayer::IsOpen();
    if (places && !notice)
        pressed = UpdatePlaces(pressed) ? 0 : pressed & ~static_cast<u64>(HidNpadButton_ZL | HidNpadButton_ZR);

    constexpr float deadzone = 0.1f;
    const auto stick = [](int which)
    {
        const HidAnalogStickState state = padGetStickPos(m_Pad, which);
        return glm::vec2(static_cast<float>(state.x), static_cast<float>(state.y)) / static_cast<float>(JOYSTICK_MAX);
    };

    if (!notice)
    {
        const float zoom = stick(1).y;
        if (std::fabs(zoom) >= deadzone)
            m_Zoom *= 1.0f + 0.015f * zoom;
        if (pressed & HidNpadButton_StickL)
        {
            m_Zoom = m_DefaultZoom;
            if (HasPlayerPosition())
                SetLayer(PlayerLayer());
            m_CameraPosition = HasPlayerPosition() ? PlayerMapPosition() : glm::vec2(0.0f);
            s_HasTarget = false;
        }

        if ((pressed & HidNpadButton_Minus) && !PlaceCard::IsOpen() && !places)
            Sync();

        // The next layer down, and from the last one the first again
        if (loaded && !PlaceCard::IsOpen() && (pressed & HidNpadButton_ZL))
            SetLayer(static_cast<Data::Layer>((static_cast<int>(m_Layer) + Data::LayerCount - 1) % Data::LayerCount));

        if (loaded && !LeftPanelOpen() && (pressed & HidNpadButton_ZR))
        {
            const bool any = !SavefileIO::CurrentState.path->segments.empty();
            m_HeroPath = any && !m_HeroPath;
            Ui::Toast(Localization::Get(!any ? Label::ToastHeroPathNone : m_HeroPath ? Label::ToastHeroPathOn : Label::ToastHeroPathOff), !any);
        }

        // X opens and closes the legend; an open card gives way to it
        if (pressed & HidNpadButton_X)
        {
            const bool open = !m_Legend->m_IsOpen;
            CloseInfoPanels();
            m_Legend->m_IsOpen = open;
        }
        if (pressed & HidNpadButton_Y)
        {
            if (m_ObjectInfo->IsOpen())
                MarkSelectedObjectFound();
            else if (HasPlayerPosition() && !PlaceCard::IsOpen())
                GlideToLink();
        }
        if ((pressed & HidNpadButton_B) && PlaceCard::IsOpen())
            EndTrip();
        else if (pressed & HidNpadButton_B)
            CloseInfoPanels(); // only one is open at a time

        const glm::vec2 move = stick(0);
        if (glm::length(move) >= deadzone)
        {
            m_CameraPosition += move * (10.0f / m_Zoom);
            s_HasTarget = false;
        }
    }

    if (!notice && !places && !LeftPanelOpen())
    {
        // The D-Pad moves the map under the aim: a step for each press, then it keeps going while held.
        const u64 dpad = HidNpadButton_Left | HidNpadButton_Right | HidNpadButton_Up | HidNpadButton_Down;
        const u64 held = padGetButtons(m_Pad);
        s_DpadHeldFrames = (held & dpad) ? s_DpadHeldFrames + 1 : 0;
        const u64 moving = (pressed & dpad) ? (pressed & dpad) : (s_DpadHeldFrames > 18 ? (held & dpad) : 0);
        const float distance = ((pressed & dpad) ? 12.0f : 5.0f) / m_Zoom;
        glm::vec2 step(0.0f);
        if (moving & HidNpadButton_Left) step.x -= distance;
        if (moving & HidNpadButton_Right) step.x += distance;
        if (moving & HidNpadButton_Up) step.y += distance;
        if (moving & HidNpadButton_Down) step.y -= distance;
        if (step.x != 0.0f || step.y != 0.0f)
        {
            m_CameraPosition += step;
            s_HasTarget = false;
        }
        // Nothing under the aim: the missing one nearest to it
        if (loaded && (pressed & HidNpadButton_A) && !OpenNearestObject(m_CameraPosition))
            FocusNearestToCenter();
    }
    else
    {
        s_DpadHeldFrames = 0;
        // Left/Right on a card: the next or previous of the icons drawn over each other where A opened it
        if (!notice && m_ObjectInfo->IsOpen() && (pressed & (HidNpadButton_Right | HidNpadButton_Left)))
            StepStack((pressed & HidNpadButton_Right) ? 1 : -1);
        if (!notice && PlaceCard::Count() > 1 && (pressed & (HidNpadButton_Right | HidNpadButton_Left)))
        {
            PlaceCard::Step((pressed & HidNpadButton_Right) ? 1 : -1);
            GoToPlace();
        }
    }

    if (s_HasTarget)
    {
        const glm::vec2 delta = s_Target - m_CameraPosition;
        if (glm::dot(delta, delta) < 1.0f)
        {
            m_CameraPosition = s_Target;
            s_HasTarget = false;
        }
        else
            m_CameraPosition += delta * 0.12f;
    }
    ClampCamera();

    // With the legend or a card open the map slides to the right, so that what is under the aim stays in the middle of
    // the part of the screen that is free.
    const float shiftTarget = notice ? 0.0f : LeftPanelWidth() * Ui::Zoom * 0.5f;
    m_ViewShift += (shiftTarget - m_ViewShift) * 0.25f;
    if (std::fabs(shiftTarget - m_ViewShift) < 0.5f)
        m_ViewShift = shiftTarget;
    UpdateViewMatrix();

    HidTouchScreenState state = {0};
    if (hidGetTouchScreenStates(&state, 1))
    {
        const glm::vec2 touch = state.count >= 1
            ? glm::vec2(state.touches[0].x - m_CameraWidth / 2, -(state.touches[0].y - m_CameraHeight / 2))
            : glm::vec2(0.0f);
        const glm::vec2 uiTouch = Ui::FromScreen(touch); // the interface has its own, zoomed, screen
        if (static_cast<int>(state.count) != s_PrevTouchCount)
        {
            s_PrevTouchCount = state.count;
            s_IsDragging = false;
            const bool onPanel = (m_Legend->m_IsOpen && m_Legend->IsPositionOn(uiTouch)) ||
                                 (m_ObjectInfo->IsOpen() && m_ObjectInfo->IsPositionOn(uiTouch)) || PlaceCard::IsPositionOn(uiTouch);
            const bool onBars = uiTouch.y < Ui::Bottom() + Ui::FooterHeight || uiTouch.y > Ui::Top();
            Data::Layer layer;
            if (state.count == 1 && !notice && !onPanel && !onBars)
            {
                s_HasTarget = false;
                if (loaded && LayerBar::LayerAt(uiTouch, layer))
                    SetLayer(layer);
                else if (!loaded || PlaceLayer::IsOpen() || !OpenNearestObject(ScreenToMap(touch)))
                {
                    s_IsDragging = true;
                    s_PrevTouch = touch;
                }
            }
        }
        if (state.count >= 1 && s_IsDragging)
        {
            m_CameraPosition += (s_PrevTouch - touch) * (0.85f / m_Zoom);
            s_PrevTouch = touch;
        }
    }
    ClampCamera();
    UpdateViewMatrix();
    // The middle of the screen is to the left of the camera while the map is shifted
    MapHd::Update(m_Layer, ScreenToMap(glm::vec2(0.0f)), m_Zoom, m_CameraWidth / (2.0f * m_Zoom), m_CameraHeight / (2.0f * m_Zoom));

    if (notice)
        m_Notice->Update();
    else if (m_Legend->m_IsOpen)
        m_Legend->Update();
}

void Map::Render()
{
    LayerImage::Render(m_Layer, &m_ProjectionMatrix, &m_ViewMatrix);
    MapHd::Render(&m_ProjectionMatrix, &m_ViewMatrix);

    const bool loaded = SavefileIO::CurrentState.loadedSavefile;
    if (loaded)
    {
        if (PlaceLayer::IsOpen())
            PlaceLayer::Render(m_Layer);
        else
        {
            if (m_HeroPath)
                RenderHeroPath();
            RenderPaths();
            RenderIcons();
            RenderSelectedObjectHighlight();
        }
        RenderPlayer();
        if (PlaceCard::IsOpen() && PlaceCard::Current().layer == m_Layer)
            PlaceCard::RenderPin(&m_ProjectionMatrix, MapToScreen(PlaceCard::Current().position));
    }
    if (loaded && !LeftPanelOpen() && !NoticeOpen() && s_Crosshair.m_Texture)
    {
        s_Crosshair.m_Position = glm::vec2(m_ViewShift, 0.0f);
        s_Crosshair.Render();
    }

    // The interface, in screen coordinates. Shapes and images are drawn as they come; all the text at the end.
    glm::mat4 still(1.0f);
    m_Font.m_ViewMatrix = &still;
    m_Font.BeginBatch();
#ifdef COMPANION_LOG_CARDS
    static bool measured = false;
    if (!measured && loaded)
    {
        measured = true;
        MeasureCards();
        Ui::FlushShapes();
        m_Font.BeginBatch();
    }
#endif
    if (m_Legend->m_IsOpen)
        m_Legend->Render();
    m_ObjectInfo->Render();
    PlaceCard::Render();
    DrawHud();
    Ui::FlushShapes();
    m_Font.RenderBatch();

    if (NoticeOpen())
        m_Notice->Render();
    m_Font.m_ViewMatrix = &m_ViewMatrix;
}

bool Map::IsInView(glm::vec2 position, float margin)
{
    // The map is drawn m_ViewShift pixels to the right
    const glm::vec2 screen = MapToScreen(position);
    const float room = margin * m_Zoom;
    return std::fabs(screen.x) <= m_CameraWidth / 2 + room && std::fabs(screen.y) <= m_CameraHeight / 2 + room;
}

glm::vec2 Map::MapToScreen(const glm::vec2& mapPosition)
{
    return (mapPosition - m_CameraPosition) * m_Zoom + glm::vec2(m_ViewShift, 0.0f);
}

glm::vec2 Map::ScreenToMap(const glm::vec2& screenPosition)
{
    return (screenPosition - glm::vec2(m_ViewShift, 0.0f)) / m_Zoom + m_CameraPosition;
}

bool Map::OpenNearestObject(const glm::vec2& mapPosition)
{
    const int opened = NearestShown(mapPosition, AimRadius / m_Zoom);
    if (opened < 0)
        return false;
    s_Stack = StackAt(opened);
    s_StackRank = 0;
    OpenObject(opened);
    return true;
}

void Map::FocusNearestToCenter()
{
    const int nearest = NearestShown(m_CameraPosition, HalfWidth * 4.0f); // from anywhere on the map
    if (nearest < 0)
    {
        Ui::Toast(Localization::Get(Label::ToastNothingMissing), true);
        return;
    }
    s_Stack.clear();
    OpenObject(nearest);
    GlideTo(s_Positions[nearest]);
}

void Map::StepStack(int step)
{
    if (!StackShown())
        return;
    const int count = static_cast<int>(s_Stack.size());
    s_StackRank = (s_StackRank + step + count) % count;
    OpenObject(s_Stack[s_StackRank]); // the camera stays: they are at the same spot
}

void Map::MarkSelectedObjectFound()
{
    const int object = m_ObjectInfo->Object();
    if (object < 0 || !CanMark(object))
        return;
    m_Found[object] = true;
    const Data::Object& data = Data::Objects()[object];
    if (ManualProgress::MarkFound(ProgressContext(), data.type, data.Key()))
        ManualProgress::Flush();
    Ui::Toast(Localization::Get(Label::ToastMarked));
}

void Map::CloseInfoPanels()
{
    m_ObjectInfo->Close();
    PlaceCard::Close();
    m_Legend->m_IsOpen = false;
}

void Map::ShowArmor(int index)
{
    const Armor::Piece& piece = Armor::Pieces()[index];
    const Armor::Status status = Armor::MakePlan(*SavefileIO::CurrentState.save).pieces[index];
    std::vector<PlaceCard::Place> places;
    for (const Armor::Source& source : piece.sources)
    {
        if (!Armor::IsOpen(source, status, *SavefileIO::CurrentState.save))
            continue;
        PlaceCard::Place place;
        place.layer = source.layer;
        place.position = OnMap(source.position);
        place.title = source.chest != 0 ? Localization::Get(Label::ArmorChest)
                      : source.who.empty() ? Localization::Get(Label::ArmorStatue)
                                           : source.who;
        if (!source.place.empty())
            place.lines.push_back(source.place);
        if (source.price > 0)
            place.lines.push_back(std::to_string(source.price) + " " + Localization::Get(source.poes ? Label::Poes : Label::PriceRupees));
        for (const Chests::Chest& chest : Chests::Rare())
        {
            if (source.chest == 0 || chest.id != source.chest)
                continue;
            if (!chest.cave.empty())
                place.lines.push_back(chest.cave);
            if (chest.way != Chests::Way::None)
                place.note = Localization::Get(static_cast<Label>(static_cast<int>(Label::ChestIce) + static_cast<int>(chest.way)));
        }
        places.push_back(std::move(place));
    }
    if (places.empty())
        return;
    const glm::vec2 from = HasPlayerPosition() ? PlayerMapPosition() : m_CameraPosition;
    std::stable_sort(places.begin(), places.end(), [&](const PlaceCard::Place& a, const PlaceCard::Place& b) {
        return glm::distance(a.position, from) < glm::distance(b.position, from);
    });
    BeginTrip();
    PlaceCard::Open(piece.name, ItemIcons::HasItem(piece.actor) ? ItemIcons::ItemPath(piece.actor)
                                                                : Data::IconOf(Data::ObjectType::RareChest, 0), std::move(places));
    m_Zoom = std::max(m_Zoom, 1.2f); // what is around it
    GoToPlace();
}

void Map::ShowPlaces(std::vector<PlaceLayer::Set> sets, int first, Label setHint)
{
    if (sets.empty())
        return;
    BeginTrip();
    s_SetHint = setHint;
    PlaceLayer::Open(std::move(sets), first, HasPlayerPosition() ? PlayerMapPosition() : m_CameraPosition,
                     HasPlayerPosition() ? PlayerLayer() : m_Layer);
    GoToMark(true);
}

bool Map::TakeTripBack()
{
    const bool back = s_Trip.back;
    s_Trip.back = false;
    return back;
}

std::string Map::SourceText(glm::vec3& dotColor, bool& hasDot, bool brief)
{
    hasDot = false;
    if (!SavefileIO::CurrentState.loadedSavefile)
        return std::string();
    return SwitchStyle::SourceText(SavefileIO::CurrentState.live ? SwitchStyle::Source::Live : ShowsCopy() ? SwitchStyle::Source::Copy
                                                                                                           : SwitchStyle::Source::Save,
                                   SavefileIO::CurrentState.saveTime, brief, dotColor, hasDot);
}

std::string Map::StackRankText()
{
    if (!StackShown())
        return std::string();
    return std::to_string(s_StackRank + 1) + " " + Localization::Get(Label::Of) + " " + std::to_string(s_Stack.size());
}

int Map::LookOf(int object)
{
    return s_Looks[object];
}

bool Map::IsManuallyMarked(int object)
{
    return m_Found[object] && !SavefileIO::CurrentState.found[object];
}

bool Map::NoticeOpen()
{
    return m_Notice->m_IsOpen;
}

Font Map::m_Font;
PadState* Map::m_Pad = nullptr;
float Map::m_Zoom = Map::m_DefaultZoom;
float Map::m_ViewShift = 0.0f;
glm::mat4 Map::m_ProjectionMatrix = glm::mat4(1.0f);
glm::mat4 Map::m_ViewMatrix = glm::mat4(1.0f);
glm::vec2 Map::m_CameraPosition = glm::vec2(0.0f);
Data::Layer Map::m_Layer = Data::Layer::Surface;
bool Map::m_HeroPath = false;
bool Map::m_HasSections = false;
std::vector<bool> Map::m_Found;
Legend* Map::m_Legend = nullptr;
ObjectInfo* Map::m_ObjectInfo = nullptr;
Dialog* Map::m_Notice = nullptr;
