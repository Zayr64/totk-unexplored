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
        "The progress could not be read from it.\nTry again with a save loaded in the game,\nor open this app with the game closed.", // GameRunningText
        "Reading the save...", // ReadingSave
        "Marked as found by you", // MarkedByYou
        "of", // Of
        "Chests", // ChestsInShrine
        "Armor & key items", // ArmorChests
        "Rare weapons", // WeaponChests
        "Opened", // Opened
        "You already have it: not opened", // ChestItemHad
        "Gives now:", // ChestGives
        ", with a random bonus", // ChestBonus
        "Now with a random bonus", // ChestBonusNow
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
        "Points", // ExpPoints
        "enemies", // ExpEnemies
        "Enemy level", // ExpEnemyLevel
        "Weapon level", // ExpWeaponLevel
        "At", // ExpNextRank
        "Max", // ExpTopRank
        "Available", // ExpAvailable
        "Bonus left", // ExpBonusLeft
        "Blood Moon", // ExpBloodMoon
        "Not there now", // ExpByQuest
        "Higher level", // ExpHigher
        "Missed", // ExpMissed
        "Complete", // ExpComplete
        "Headshots, perfect guards, perfect dodges and no damage taken", // ExpHowBonus
        "from level", // ExpFromLevel
        "For upgrades", // ReserveForUpgrades
        "For new armor", // ReserveForNewArmor
        "Enough", // ReserveEnough
        "No armor takes it", // ReserveNoUse
        "Upgrades left", // ReserveUpgradesLeft
        "after another fairy", // ReserveAfterFairy
        "Rupees: upgrades", // ReserveRupeesUpgrades
        "Rupees: new armor", // ReserveRupeesArmor
        "Upgrades", // ReserveUpgrades
        "Armor to get", // ReserveArmorToGet
        "From", // ReserveFrom
        "No place on the map", // ReserveNowhere
        "In the wild", // ReserveWild
        "Shops, from", // ReserveShops
        "spare", // ReserveSpare
        "Cheapest", // HintCheapest
        "Best", // HintBest
        "Yellow hearts", // HintYellowHearts
        "Ingredients: free only", // HintFreeOnly
        "Ingredients: whole pouch", // HintWholePouch
        "See the list", // HintSeeList
        "Full heal", // DishesFullHeal
        "New dishes", // DishesNew
        "attack up", // DishesAttack
        "defense up", // DishesDefense
        "speed up", // DishesSpeed
        "stealth up", // DishesStealth
        "heat resistance", // DishesHeat
        "cold resistance", // DishesCold
        "shock resistance", // DishesShock
        "flame guard", // DishesFlame
        "gloom resistance", // DishesGloom
        "slip resistance", // DishesSlip
        "swim speed up", // DishesSwim
        "glow", // DishesGlow
        "attack up in the heat", // DishesAttackHeat
        "attack up in the cold", // DishesAttackCold
        "attack up in storms", // DishesAttackStorm
        "yellow hearts", // DishesYellowHearts
        "mends hearts lost to gloom", // DishesGloomHearts
        "extra stamina", // DishesExtraStamina
        "refill your stamina", // DishesStamina
        "heal your hearts", // DishesHearts
        "BEST", // DishesBest
        "CHEAPEST AS STRONG", // DishesCheapest
        "CHEAPEST TO HEAL EVERY HEART", // DishesCheapestHeal
        "NOTHING HEALS THEM ALL: THE MOST", // DishesMostHeal
        "OR ANY YELLOW-HEART DISH", // DishesAnyHearty
        "CHEAPEST TO REFILL YOUR STAMINA", // DishesCheapestStamina
        "NOTHING REFILLS IT ALL: THE MOST", // DishesMostStamina
        "NEVER MADE", // DishesNeverMade
        "Lv", // DishesLevel
        "hearts", // DishesUnitHearts
        "yellow hearts", // DishesUnitYellow
        "wheels", // DishesUnitWheels
        "mends", // DishesMends
        "and every heart", // DishesEveryHeart
        "Critical", // DishesCritical
        "or", // DishesOr
        "level", // DishesCriticalLevel
        "hearty dish", // DishesHeartyDish
        "to cook", // DishesToCook
        "nothing", // DishesNothing
        "nothing free", // DishesNothingFree
        "Nothing free makes this. Y looks in the whole pouch.", // DishesNoneFree
        "Nothing in the pouch makes this.", // DishesNonePouch
        "reserved", // DishesReserved
        "Whole pouch: may use what the armor takes", // DishesWhole
        "Made:", // DishesMade
        "Every dish of the book was made.", // DishesAllMade
        "on a fire", // DishesOnFire
        "in the cold", // DishesInCold
        "in a hot spring", // DishesInSpring
        "any", // DishesAny
        "another", // DishesAnother
        "Zonai part", // DishesTagGolem
        "odd plant", // DishesTagForeign
        "mineral", // DishesTagOre
        "critter", // DishesTagInsect
        "monster part", // DishesTagEnemy
        "meat", // DishesTagMeat
        "fish", // DishesTagFish
        "fruit", // DishesTagFruit
        "mushroom", // DishesTagMushroom
        "vegetable", // DishesTagPlant
        "spice", // DishesTagSpice
        "Nearest", // PlacesNearest
        "Next nearest", // HintNext
        "Source", // HintSource
        "Enemy", // HintEnemy
        "Whole map", // HintWholeMap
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
        "Could not read the game", // ToastNotLive
        "Synced with the game", // ToastSynced
        "Synced with the game: nothing new", // ToastNoChange
        "new", // NewSince
        "Sync", // HintSync
    };

    static_assert(sizeof(english) / sizeof(english[0]) == static_cast<size_t>(Localization::Text::Count), "English strings are incomplete");
}

const std::string& Localization::Get(Text text)
{
    return english[static_cast<unsigned int>(text)];
}
