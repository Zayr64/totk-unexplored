#include "PlaceLayer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include <glm/geometric.hpp>

#include "Canvas.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Localization.h"
#include "Map.h"
#include "MapIcons.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"
#include "Ui.h"

using Label = Localization::Text;

namespace
{
    constexpr float UnitsPerMetre = 0.25f; // the map's
    constexpr float ClusterPixels = 54.0f; // places nearer than this on the screen are one mark
    constexpr float DiscRadius = 21.0f, IconPixels = 34.0f;
    constexpr int MostMarks = 800; // on the screen at once: at the farthest zoom they are some 400
    constexpr int NoStep = -1000;

    std::vector<PlaceLayer::Set> s_Sets;
    int s_Set = 0;
    glm::vec2 s_From(0.0f);
    glm::vec2 s_Target(0.0f);
    Data::Layer s_Layer = Data::Layer::Surface;
    std::array<std::vector<Places::Place>, Data::LayerCount> s_Of; // of the set, in each layer
    std::vector<Places::Cluster> s_Marks; // of s_MarksLayer at the zoom of s_MarksStep, the nearest first
    int s_MarksStep = NoStep;
    Data::Layer s_MarksLayer = Data::Layer::Surface;
    int s_Stop = 0; // the mark the map went to
    bool s_Moved = false; // the next marks take the map to the nearest
    std::unique_ptr<MapIcons> s_Icons;
    std::unique_ptr<TexturedQuad> s_Picture;

    glm::vec2 OnMap(const Places::Place& place)
    {
        return glm::vec2(place.x, -place.z) * UnitsPerMetre;
    }

    std::vector<Places::Place>& Of(Data::Layer layer)
    {
        return s_Of[static_cast<size_t>(layer)];
    }

    std::string DistanceText(float metres)
    {
        if (metres < 1000.0f)
            return std::to_string(static_cast<int>(std::round(metres / 10.0f)) * 10) + " m";
        return std::to_string(static_cast<int>(metres / 1000.0f)) + "." + std::to_string(static_cast<int>(metres / 100.0f) % 10) + " km";
    }

    // The marks of a layer at the map's zoom. They are made again at each half of a doubling of the zoom, not at every
    // frame of it; the one the map went to last stays the current one.
    void MakeMarks(Data::Layer layer)
    {
        const int step = static_cast<int>(std::floor(std::log2(Map::m_Zoom) * 2.0f));
        if (step == s_MarksStep && layer == s_MarksLayer)
            return;
        s_MarksStep = step;
        s_MarksLayer = layer;
        const float smallest = std::pow(2.0f, static_cast<float>(step) * 0.5f); // zoom of the step
        s_Marks = Places::Together(Of(layer), ClusterPixels / smallest / UnitsPerMetre);
        std::stable_sort(s_Marks.begin(), s_Marks.end(), [](const Places::Cluster& a, const Places::Cluster& b) {
            return glm::distance(OnMap(a.at), s_From) < glm::distance(OnMap(b.at), s_From);
        });
        s_Stop = 0;
        if (s_Marks.empty())
            return;
        if (s_Moved)
        {
            s_Moved = false;
            s_Target = OnMap(s_Marks[0].at);
            return;
        }
        for (size_t i = 1; i < s_Marks.size(); ++i)
            if (glm::distance(OnMap(s_Marks[i].at), s_Target) < glm::distance(OnMap(s_Marks[s_Stop].at), s_Target))
                s_Stop = static_cast<int>(i);
    }

    // The places of the set by layer, and the layer to start in: the one shown if it has any, else the one with the most
    void TakeSet()
    {
        const PlaceLayer::Set& set = s_Sets[s_Set];
        for (std::vector<Places::Place>& places : s_Of)
            places.clear();
        for (const Places::Place& place : set.places)
            Of(place.layer).push_back(place);
        if (Of(s_Layer).empty())
            s_Layer = static_cast<Data::Layer>(std::max_element(s_Of.begin(), s_Of.end(), [](const std::vector<Places::Place>& a,
                          const std::vector<Places::Place>& b) { return a.size() < b.size(); }) - s_Of.begin());
        s_MarksStep = NoStep;
        s_Moved = true;
        if (s_Icons != nullptr)
            s_Icons->Destroy();
        s_Icons.reset();
        s_Picture.reset();
        if (set.picture.empty())
            return;
        s_Icons.reset(new MapIcons());
        s_Icons->Init(set.picture, MostMarks);
        s_Picture.reset(new TexturedQuad());
        s_Picture->Create(set.picture);
    }
}

void PlaceLayer::Open(std::vector<Set> sets, int first, const glm::vec2& from, Data::Layer layer)
{
    s_Sets = std::move(sets);
    s_Set = first;
    s_From = from;
    s_Layer = layer;
    TakeSet();
}

void PlaceLayer::Close()
{
    s_Sets.clear();
    s_Marks.clear();
    if (s_Icons != nullptr)
        s_Icons->Destroy();
    s_Icons.reset();
    s_Picture.reset();
}

void PlaceLayer::Destroy()
{
    Close();
}

bool PlaceLayer::IsOpen()
{
    return !s_Sets.empty();
}

int PlaceLayer::SetCount()
{
    return static_cast<int>(s_Sets.size());
}

void PlaceLayer::StepSet(int step)
{
    s_Set = (s_Set + step + SetCount()) % SetCount();
    TakeSet();
}

int PlaceLayer::StopCount()
{
    return static_cast<int>(s_Marks.size());
}

void PlaceLayer::StepStop(int step)
{
    if (s_Marks.empty())
        return;
    s_Stop = (s_Stop + step + StopCount()) % StopCount();
    s_Target = OnMap(s_Marks[s_Stop].at);
}

bool PlaceLayer::HasOtherLayers()
{
    return IsOpen() && Of(s_Layer).size() < s_Sets[s_Set].places.size();
}

void PlaceLayer::StepLayer(int step)
{
    if (!HasOtherLayers())
        return;
    int layer = static_cast<int>(s_Layer);
    do
        layer = (layer + step + Data::LayerCount) % Data::LayerCount;
    while (s_Of[layer].empty());
    s_Layer = static_cast<Data::Layer>(layer);
    s_MarksStep = NoStep;
    s_Moved = true;
}

void PlaceLayer::Prepare()
{
    MakeMarks(s_Layer);
}

Data::Layer PlaceLayer::TargetLayer()
{
    return s_Layer;
}

const glm::vec2& PlaceLayer::Target()
{
    return s_Target;
}

void PlaceLayer::Render(Data::Layer layer)
{
    if (!IsOpen())
        return;
    s_Layer = layer; // the bar of the layers changes it too
    MakeMarks(layer);
    std::vector<const Places::Cluster*> seen;
    for (const Places::Cluster& mark : s_Marks)
        if (Map::IsInView(OnMap(mark.at), 40.0f / Map::m_Zoom) && seen.size() < static_cast<size_t>(MostMarks))
            seen.push_back(&mark);
    int drawn = 0;
    const auto flushSome = [&drawn]() // the batch takes some 12,000 vertices
    {
        if (++drawn % 40 == 0)
            Ui::FlushShapes(Map::m_ProjectionMatrix);
    };
    for (const Places::Cluster* mark : seen)
    {
        const glm::vec2 at = Map::MapToScreen(OnMap(mark->at));
        Ui::Shapes().AddCircle(at, DiscRadius + 1.5f, glm::vec4(Ui::Colors::Accent, 0.9f));
        Ui::Shapes().AddCircle(at, DiscRadius, glm::vec4(0.04f, 0.07f, 0.09f, 1.0f));
        flushSome();
    }
    Ui::FlushShapes(Map::m_ProjectionMatrix);
    if (s_Icons != nullptr)
    {
        s_Icons->Clear();
        for (const Places::Cluster* mark : seen)
            s_Icons->Add(OnMap(mark->at), IconPixels / Map::m_Zoom);
        s_Icons->Render(Map::m_ProjectionMatrix, Map::m_ViewMatrix);
    }
    // How many places a mark stands for, on its lower right
    constexpr float Scale = 0.36f, PillHeight = 21.0f;
    glm::mat4 still(1.0f);
    glm::mat4* const view = Map::m_Font.m_ViewMatrix;
    Map::m_Font.m_ViewMatrix = &still;
    Map::m_Font.BeginBatch();
    for (const Places::Cluster* mark : seen)
    {
        if (mark->count < 2)
            continue;
        const std::string text = std::to_string(mark->count);
        const glm::vec2 at = Map::MapToScreen(OnMap(mark->at)) + glm::vec2(15.0f, -17.0f);
        const float width = std::max(PillHeight, Ui::TextWidth(text, Scale) * Ui::Zoom + 11.0f);
        Ui::Shapes().AddRoundedRect(at.x - width * 0.5f, at.y - PillHeight * 0.5f, at.x + width * 0.5f, at.y + PillHeight * 0.5f,
                                    PillHeight * 0.5f, glm::vec4(Ui::Colors::Accent, 1.0f));
        const glm::vec2 middle = Ui::FromScreen(at);
        Ui::Text(text, glm::vec2(middle.x, middle.y - SwitchStyle::CapHeight(Map::m_Font, Scale) * 0.5f), Scale,
                 glm::vec3(0.02f, 0.05f, 0.07f), ALIGN_CENTER);
        flushSome();
    }
    Ui::FlushShapes(Map::m_ProjectionMatrix);
    Map::m_Font.RenderBatch();
    Map::m_Font.m_ViewMatrix = view;
}

void PlaceLayer::RenderPanel(Data::Layer layer)
{
    if (!IsOpen())
        return;
    constexpr float Pad = 12.0f, Box = 48.0f, NameScale = 0.44f, LineScale = Ui::CardSmall;
    const Set& set = s_Sets[s_Set];
    const std::string dot = "  \xC2\xB7  ";
    const std::string count = std::string(Data::LayerName(layer)) + ": " + Canvas::Number(static_cast<int>(Of(layer).size()));
    const std::string source = set.label.empty() ? count : set.label + dot + count;
    std::string place;
    if (!s_Marks.empty())
    {
        const Places::Place& at = s_Marks[s_Stop].at;
        place = DistanceText(glm::distance(OnMap(at), s_From) / UnitsPerMetre);
        if (s_Marks.size() > 1)
            place = Localization::Get(Label::PlacesNearest) + " " + std::to_string(s_Stop + 1) + " " + Localization::Get(Label::Of) + " " +
                    std::to_string(s_Marks.size()) + dot + place;
        std::string note = Places::CaveName(at.cave);
        for (size_t i = 0; i < set.notes.size(); ++i)
            if (set.places[i].layer == at.layer && set.places[i].x == at.x && set.places[i].z == at.z)
            {
                note = set.notes[i];
                break;
            }
        if (!note.empty())
            place += dot + note;
    }
    const float nameWidth = Ui::TextWidth(set.name, NameScale);
    const float amountWidth = set.amount.empty() ? 0.0f : Ui::TextWidth(set.amount, NameScale) + 14.0f;
    // Which of the sources
    const std::string rank = SetCount() > 1 ? std::to_string(s_Set + 1) + "/" + std::to_string(SetCount()) : std::string();
    const float rankWidth = rank.empty() ? 0.0f : Ui::TextWidth(rank, LineScale) + 24.0f;
    const float inner = std::max(std::max(nameWidth + amountWidth + rankWidth, Ui::TextWidth(source, LineScale)), Ui::TextWidth(place, LineScale));
    const float left = Ui::Left() + 16.0f, top = Ui::Top() - 14.0f, height = 92.0f;
    const float textLeft = left + Pad + Box + 12.0f, right = textLeft + inner + 16.0f;
    Ui::Shapes().AddRoundedRect(left, top - height, right, top, SwitchStyle::Corner(12.0f), Ui::Colors::Bar);
    float baseline = top - 29.0f;
    Ui::Text(set.name, glm::vec2(textLeft, baseline), NameScale, Ui::Colors::Text);
    if (!set.amount.empty())
        Ui::Text(set.amount, glm::vec2(textLeft + nameWidth + 14.0f, baseline), NameScale, Ui::Colors::Gold);
    if (!rank.empty())
        Ui::Text(rank, glm::vec2(right - 16.0f, baseline), LineScale, Ui::Colors::TextDim, ALIGN_RIGHT);
    Ui::Text(source, glm::vec2(textLeft, baseline - 26.0f), LineScale, Ui::Colors::Accent);
    if (!place.empty())
        Ui::Text(place, glm::vec2(textLeft, baseline - 49.0f), LineScale, Ui::Colors::TextDim);
#ifdef COMPANION_LOG_CARDS
    if (right > Ui::Right() - 60.0f)
        printf("PANELOVER\t%.1f\t%s\n", right, set.name.c_str());
#endif
    Ui::FlushShapes();
    if (s_Picture == nullptr || s_Picture->m_Texture == nullptr || s_Picture->m_Texture->m_Height <= 0)
        return;
    s_Picture->m_ProjectionMatrix = Ui::Projection();
    s_Picture->m_ViewMatrix = nullptr;
    s_Picture->m_Scale = Box / static_cast<float>(s_Picture->m_Texture->m_Height);
    s_Picture->m_Position = glm::vec2(left + Pad + Box * 0.5f, top - height * 0.5f);
    s_Picture->Render();
}
