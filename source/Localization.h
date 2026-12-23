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
        ChestsInShrine,
        ArmorChests, // in the order of Chests::Group
        WeaponChests,
        Opened,
        ChestItemHad,
        ChestIce, // in the order of Chests::Way
        ChestSludge,
        ChestSand,
        ChestCrack,
        ChestBuried,
        ChestCovered,
        ChestCage,
        ChestVine,
        ChestConstruct,
        ChestCart,
        ChestEnemies,
        ChestYiga,
        MainQuest, // in the order of Quests::Kind
        SideAdventure,
        ShrineQuest,
        SideQuest,
        QuestInProgress,
        QuestNotTaken,
        QuestNotYet,
        QuestAfterTaking, // in the order of Quests::Until
        QuestDuring,
        QuestAfter,
        QuestGivenBy,
        QuestNoMarker,
        HintSection,
        HintPage,
        HintGroup,
        HintShowOnMap,
        HintOtherPlaces,
        HintHeroPath,
        ToastHeroPathOn,
        ToastHeroPathOff,
        ToastHeroPathNone,
        ArmorPieces,
        ArmorStars,
        GreatFairies,
        ArmorMaterialsFor, // a number follows
        ArmorUpgradeNow, // in the order of Armor::State
        ArmorNeedMaterials,
        ArmorNeedFairy,
        ArmorMissing,
        ArmorNotCarried,
        ArmorComplete,
        ArmorForSale, // in the order of the ways to get one (ArmorTab)
        ArmorInChest,
        ArmorSaleLater,
        ArmorOther,
        ArmorHead, // in the order of the slots
        ArmorBody,
        ArmorLegs,
        ArmorReadyFor, // a star follows
        ArmorNeedsFairy,
        ArmorShortMaterials,
        ArmorShortRupees,
        ArmorHadNotCarried,
        ArmorAllStars,
        ArmorNoUpgrades,
        ArmorShares,
        ArmorOtherWay,
        ArmorNotForSaleYet,
        ArmorChest,
        ArmorStatue,
        ArmorPlaces,
        Rupees,
        Poes,
        PriceRupees,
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
        RegionMissing, // after how many
        ToastNewerUnread,
        Count
    };

    const std::string& Get(Text text);
}
