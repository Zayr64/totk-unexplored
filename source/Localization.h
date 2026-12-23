#pragma once

#include <string>

// User interface strings. The app is English only. The names of the types of objects are in TypeInfo.h.
namespace Localization
{
    enum class Text
    {
        ChooseProfile,
        TryAgain,
        NoSaveTitle,
        NoSaveText,
        DamagedSaveTitle,
        DamagedSaveText,
        NoProfileTitle,
        NoProfileText,
        ProfileErrorTitle,
        ProfileErrorText,
        GameRunningTitle,
        GameRunningText,
        ReadingSave,
        MarkedByYou,
        Of,
        HintOpen,
        HintNearestMissing,
        HintLink,
        HintLayer,
        HintLegend,
        HintBack,
        HintMarkFound,
        HintOthersHere,
        HintMove,
        HintShowHide,
        HintClose,
        HintResetZoom,
        HintExit,
        ToastMarked,
        ToastNothingMissing,
        ToastNewerUnread,
        Count
    };

    const std::string& Get(Text text);
}
