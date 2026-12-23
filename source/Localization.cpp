#include "Localization.h"

namespace
{
    const std::string english[] = {
        "Choose profile", // ChooseProfile
        "Try again", // TryAgain
        "No save found", // NoSaveTitle
        "This profile has no Tears of the Kingdom save.", // NoSaveText
        "The save could not be read", // DamagedSaveTitle
        "The saves of this profile are damaged or incomplete.", // DamagedSaveText
        "No profile chosen", // NoProfileTitle
        "Choose the profile that plays Tears of the Kingdom.", // NoProfileText
        "The profiles could not be read", // ProfileErrorTitle
        "The console did not answer.", // ProfileErrorText
        "The game is open", // GameRunningTitle
        "Open this app once with the game closed.\nIt keeps a copy of the save to show while you play.", // GameRunningText
        "Reading the save...", // ReadingSave
        "Marked as found by you", // MarkedByYou
        "of", // Of
        "Open", // HintOpen
        "Nearest missing", // HintNearestMissing
        "Link", // HintLink
        "Layer", // HintLayer
        "Legend", // HintLegend
        "Back", // HintBack
        "Mark found", // HintMarkFound
        "Others here", // HintOthersHere
        "Move", // HintMove
        "Show / hide", // HintShowHide
        "Close", // HintClose
        "Reset zoom", // HintResetZoom
        "Exit", // HintExit
        "Marked as found", // ToastMarked
        "Nothing missing in this layer, in the categories shown", // ToastNothingMissing
        "A newer save could not be read", // ToastNewerUnread
    };

    static_assert(sizeof(english) / sizeof(english[0]) == static_cast<size_t>(Localization::Text::Count), "English strings are incomplete");
}

const std::string& Localization::Get(Text text)
{
    return english[static_cast<unsigned int>(text)];
}
