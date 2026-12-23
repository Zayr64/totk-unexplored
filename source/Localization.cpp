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
        "Chests", // ChestsInShrine
        "Armor & key items", // ArmorChests
        "Rare weapons", // WeaponChests
        "Opened", // Opened
        "You already have it: not opened", // ChestItemHad
        "Frozen in ice: melt it", // ChestIce
        "Stuck in sludge: wash it off", // ChestSludge
        "In a pile of sand: blow it away", // ChestSand
        "Break the cracked rock", // ChestCrack
        "Buried: pull it out with Ultrahand", // ChestBuried
        "Under other things", // ChestCovered
        "In a cage", // ChestCage
        "Held by vines", // ChestVine
        "Held by a Construct", // ChestConstruct
        "On an enemy's cart", // ChestCart
        "Defeat the whole camp", // ChestEnemies
        "Defeat the Yiga here", // ChestYiga
        "Main quest", // MainQuest
        "Side adventure", // SideAdventure
        "Shrine quest", // ShrineQuest
        "Side quest", // SideQuest
        "In progress", // QuestInProgress
        "Not taken yet", // QuestNotTaken
        "Not available yet: something else first", // QuestNotYet
        "After taking:", // QuestAfterTaking (a quest follows these three)
        "During:", // QuestDuring
        "After:", // QuestAfter
        "Given by", // QuestGivenBy (a name follows)
        "No marker in the game for this step: where the quest was taken", // QuestNoMarker
        "Section", // HintSection
        "Page", // HintPage
        "Group", // HintGroup
        "Show on map", // HintShowOnMap
        "Other places", // HintOtherPlaces
        "Hero's Path", // HintHeroPath
        "Hero's Path on", // ToastHeroPathOn
        "Hero's Path off", // ToastHeroPathOff
        "No Hero's Path in the save", // ToastHeroPathNone
        "Pieces", // ArmorPieces
        "Stars", // ArmorStars
        "Great Fairies", // GreatFairies
        "materials for", // ArmorMaterialsFor (a number follows)
        "Upgrade now", // ArmorUpgradeNow
        "Need materials", // ArmorNeedMaterials
        "Need a fairy", // ArmorNeedFairy
        "Missing", // ArmorMissing
        "Not carried", // ArmorNotCarried
        "Complete", // ArmorComplete
        "For sale", // ArmorForSale
        "In a chest", // ArmorInChest
        "For sale later", // ArmorSaleLater
        "Other", // ArmorOther
        "Head", // ArmorHead
        "Body", // ArmorBody
        "Legs", // ArmorLegs
        "Ready for", // ArmorReadyFor (a star follows)
        "needs another Great Fairy", // ArmorNeedsFairy
        "short of materials", // ArmorShortMaterials
        "short of rupees", // ArmorShortRupees
        "Had, not carried now", // ArmorHadNotCarried
        "All stars", // ArmorAllStars
        "No upgrades", // ArmorNoUpgrades
        "Shares materials with other ready pieces", // ArmorShares
        "Not in a chest or a shop", // ArmorOtherWay
        "Not for sale yet", // ArmorNotForSaleYet
        "Chest", // ArmorChest
        "Statue", // ArmorStatue
        "places", // ArmorPlaces
        "Rupees", // Rupees
        "poes", // Poes
        "rupees", // PriceRupees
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
        "missing", // RegionMissing
        "A newer save could not be read", // ToastNewerUnread
    };

    static_assert(sizeof(english) / sizeof(english[0]) == static_cast<size_t>(Localization::Text::Count), "English strings are incomplete");
}

const std::string& Localization::Get(Text text)
{
    return english[static_cast<unsigned int>(text)];
}
