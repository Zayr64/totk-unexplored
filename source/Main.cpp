#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <switch.h>

#include "App.h"
#include "ArmorTab.h"
#include "Canvas.h"
#include "DishesTab.h"
#include "ExpTab.h"
#include "Graphics/InitGL.h"
#include "Header.h"
#include "ItemIcons.h"
#include "Legend.h"
#include "LiveCheck.h"
#include "Localization.h"
#include "Log.h"
#include "ManualProgress.h"
#include "Map.h"
#include "Measure.h"
#include "ReserveTab.h"
#include "SavefileIO.h"
#include "Settings.h"
#include "SwitchStyle.h"
#include "Ui.h"

namespace
{
    const char* const SettingsPath = APP_FOLDER "/settings.txt";
    const char* const ManualProgressPath = APP_FOLDER "/manual_progress.dat";

    bool s_OpenGLInitialized = false;
    bool s_RomfsInitialized = false;
    bool s_PreserveFutureSettings = false; // of a later version of the app: not written over

    bool SaveSettings()
    {
        SettingsIO::Settings settings;
        settings.cameraX = Map::m_CameraPosition.x;
        settings.cameraY = Map::m_CameraPosition.y;
        settings.zoom = Map::m_Zoom;
        settings.legendOpen = Map::m_Legend->m_IsOpen;
        settings.layer = static_cast<int>(Map::m_Layer);
        settings.heroPath = Map::m_HeroPath;
        for (int i = 0; i < Data::TypeCount; ++i)
            settings.visible[i] = Map::m_Legend->m_Show[i];
        std::ofstream file(SettingsPath);
        return file.is_open() && SettingsIO::Save(file, settings);
    }

    void LoadSettings()
    {
        SettingsIO::Settings settings;
        std::ifstream file(SettingsPath);
        if (file.is_open())
        {
            const SettingsIO::LoadResult result = SettingsIO::Load(file, settings);
            s_PreserveFutureSettings = result == SettingsIO::LoadResult::FutureVersion;
            if (s_PreserveFutureSettings)
                Log("Settings file uses an unsupported future version");
            else if (result == SettingsIO::LoadResult::Invalid)
                Log("Ignoring invalid settings file");
            if (result != SettingsIO::LoadResult::Current)
                settings = SettingsIO::Settings();
        }
        else
            Log("No settings file: the defaults");
        // The map holds the camera and the zoom inside its limits
        Map::m_CameraPosition = glm::vec2(settings.cameraX, settings.cameraY);
        Map::m_Zoom = settings.zoom;
        Map::m_Legend->m_IsOpen = settings.legendOpen;
        for (int i = 0; i < Data::TypeCount; ++i)
            Map::m_Legend->m_Show[i] = settings.visible[i];
        Map::SetLayer(static_cast<Data::Layer>(settings.layer));
        Map::m_HeroPath = settings.heroPath;
    }

    void LoadManualProgress()
    {
        std::ifstream file(ManualProgressPath);
        if (!file.is_open())
            return;
        const ManualProgress::LoadResult result = ManualProgress::Load(file);
        if (result == ManualProgress::LoadResult::FutureVersion)
            Log("Manual progress file uses an unsupported future version");
        else if (result == ManualProgress::LoadResult::Invalid)
            Log("Ignoring invalid manual progress file");
    }

    void SaveFiles()
    {
        if (!SavefileIO::DirectoryExists(APP_FOLDER))
            mkdir(APP_FOLDER, 0777);
        if (s_PreserveFutureSettings)
            Log("Preserved future settings file");
        else
            Log(SaveSettings() ? "Saved settings" : "Failed to save settings");
        if (!ManualProgress::CanPersist())
            Log("Preserved future manual progress file");
        else if (!ManualProgress::Flush())
            Log("Failed to save manual progress");
    }

    void CleanUp()
    {
        Log("SHUTDOWN: map cleanup begin");
        ItemIcons::Destroy();
        Map::Destroy();
        if (s_RomfsInitialized)
            romfsExit();
        if (s_OpenGLInitialized)
            deinitEgl();
        Log("SHUTDOWN: complete");
        appletUnlockExit();
    }

    // The bar at the top, with where the progress comes from
    void RenderHeader(int section, const std::vector<int>& sections, bool saveRead)
    {
        glm::vec3 dot(0.0f);
        bool hasDot = false;
        std::string source, brief;
        if (SavefileIO::CurrentState.loadedSavefile)
        {
            brief = Map::SourceText(dot, hasDot, true);
            source = Map::SourceText(dot, hasDot);
        }
        else if (!saveRead)
            source = brief = Localization::Get(Localization::Text::ReadingSave); // the first frames
        const int rupees = SavefileIO::CurrentState.loadedSavefile ? SavefileIO::CurrentState.save->rupees : -1;
        Header::Render(section, sections, rupees, source, brief, hasDot ? &dot : nullptr);
    }

    // Those whose file is on the SD card
    std::vector<int> Sections()
    {
        std::vector<int> sections(1, Header::Map);
        if (DishesTab::HasData())
            sections.push_back(Header::Dishes);
        if (ReserveTab::HasData())
            sections.push_back(Header::Reserve);
        if (ArmorTab::HasData())
            sections.push_back(Header::Armor);
        if (ExpTab::HasData())
            sections.push_back(Header::Exp);
        return sections;
    }

    // The section `step` places after another, around
    int Next(const std::vector<int>& sections, int section, int step)
    {
        const int count = static_cast<int>(sections.size());
        int at = 0;
        while (at + 1 < count && sections[at] != section)
            ++at;
        return sections[(at + step + count) % count];
    }
}

int main()
{
    LogInit();
    Measure::Start();
    Log("START: main");

    // To clean the memory up when the app closes
    if (R_FAILED(appletLockExit()))
        Log("appletLockExit() failed");

    if (R_FAILED(romfsInit()))
        Log("romfsInit() failed");
    else
        s_RomfsInitialized = true;
    Measure::Step("romfs");

    // A single player with the standard controllers
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    s_OpenGLInitialized = initEgl(nwindowGetDefault());
    if (!s_OpenGLInitialized)
    {
        Log("OpenGL failed to initialize");
        CleanUp();
        return EXIT_FAILURE;
    }
    gladLoadGL();
    Log("START: OpenGL complete");
    Measure::Step("EGL and GL");
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // The handheld mode's buttons as well as the first controller's
    PadState pad;
    padInitializeDefault(&pad);

    // The panels of the map start under the header (the legend lays its cells out when it is made).
    Ui::SetTopInset(Header::Height());
    if (!Map::Init())
    {
        Log("START: map initialization failed");
        CleanUp();
        return EXIT_FAILURE;
    }
    Map::m_Pad = &pad;
    Measure::Step("map, icons and font");
    LoadSettings();
    LoadManualProgress();

    ItemIcons::Init();
    const std::vector<int> sections = Sections();
    Map::m_HasSections = sections.size() > 1;
    int section = Header::Map;
    int asked = Header::Map; // the one that has places on the map: B goes back to it
    bool firstFrameDrawn = false;
    bool saveRead = false;
    int framesToLiveCheck = 10; // after the save is on the screen
    while (appletMainLoop())
    {
        padUpdate(&pad);
        const u64 pressed = padGetButtonsDown(&pad);
        if (pressed & HidNpadButton_Plus)
            break;
        // The other sections, around; not under a notice, which is over the map and takes the buttons
        if (Map::NoticeOpen())
            section = Header::Map;
        else if (pressed & (HidNpadButton_L | HidNpadButton_R))
            section = Next(sections, section, pressed & HidNpadButton_R ? 1 : -1);

        const glm::vec4& around = SwitchStyle::Background; // around the map
        glClearColor(around.r, around.g, around.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        Ui::Tick();
        switch (section)
        {
        case Header::Dishes: DishesTab::Update(pad); break;
        case Header::Reserve: ReserveTab::Update(pad); break;
        case Header::Armor: ArmorTab::Update(pad); break;
        case Header::Exp: ExpTab::Update(pad); break;
        default:
            Map::Update();
            Map::Render();
            if (Map::TakeTripBack())
                section = asked;
        }
        if (!Map::NoticeOpen()) // the notice is over everything
        {
            Canvas::Begin();
            RenderHeader(section, sections, saveRead);
            switch (section)
            {
            case Header::Dishes: DishesTab::Render(); break;
            case Header::Reserve: ReserveTab::Render(); break;
            case Header::Armor: ArmorTab::Render(); break;
            case Header::Exp: ExpTab::Render(); break;
            default: break;
            }
            Canvas::End();
        }
        // What a section asks the map to show
        std::vector<PlaceLayer::Set> places;
        int first = 0;
        const int piece = ArmorTab::TakeRequest();
        const bool material = ReserveTab::TakeRequest(places, first) || DishesTab::TakeRequest(places, first), enemy = ExpTab::TakeRequest(places, first);
        if (piece >= 0)
            Map::ShowArmor(piece);
        else if (material || enemy)
            Map::ShowPlaces(std::move(places), first, material ? Localization::Text::HintSource : Localization::Text::HintEnemy);
        if (piece >= 0 || material || enemy)
        {
            asked = section;
            section = Header::Map;
        }

        // After a first frame, which says what it waits for
        if (firstFrameDrawn && !saveRead)
        {
            saveRead = true;
            Measure::Step("first frame");
            Map::ReadSave(false);
            Measure::Step("save read");
        }

        eglSwapBuffers(s_display, s_surface);
        firstFrameDrawn = true;
        if (saveRead && framesToLiveCheck > 0 && --framesToLiveCheck == 0)
        {
            const SavefileIO::SaveState& shown = SavefileIO::CurrentState;
            LiveCheck::Run(shown.loadedSavefile ? shown.save.get() : nullptr);
            Measure::Step("live check");
        }
    }

    Measure::Step("exit");
    Log("Exiting...");
    SaveFiles();
    CleanUp();
    return EXIT_SUCCESS;
}
