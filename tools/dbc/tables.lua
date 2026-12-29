-- SPDX-License-Identifier: GPL-3.0-or-later
-- What the definitions do not say of the tables of the 3.3.5a client (build 12340), read in its code.
--
-- The names of tables and columns come from the definitions of WoWDBDefs (https://github.com/wowdev/WoWDBDefs), under the
-- Creative Commons Attribution-ShareAlike 4.0 licence (https://creativecommons.org/licenses/by-sa/4.0/). They were changed:
-- `columns` below names, renames, joins and types some columns, and `tables` leaves some out.

return {
  -- The commit of https://github.com/wowdev/WoWDBDefs the committed files were made from.
  commit = "f7071517cd5f0d04e0abe90cdd377ad08e9cf2e3",

  -- The tables of the service. AnimationData, Emotes, Light, LightParams and LightSkybox are left out: the client holds no
  -- 3.3.5 row of them.
  tables = {
    "Achievement", "Achievement_Category", "Achievement_Criteria", "AreaGroup", "AreaPOI", "AreaTable", "AreaTrigger",
    "AttackAnimKits", "AttackAnimTypes", "AuctionHouse", "BankBagSlotPrices", "BannedAddons", "BarberShopStyle",
    "BattlemasterList", "CameraShakes", "Cfg_Categories", "Cfg_Configs", "CharacterFacialHairStyles", "CharBaseInfo",
    "CharHairGeosets", "CharSections", "CharStartOutfit", "CharTitles", "ChatChannels", "ChatProfanity", "ChrClasses",
    "ChrRaces", "CinematicCamera", "CinematicSequences", "CreatureDisplayInfo", "CreatureDisplayInfoExtra",
    "CreatureFamily", "CreatureModelData", "CreatureMovementInfo", "CreatureSoundData", "CreatureSpellData",
    "CreatureType", "CurrencyCategory", "CurrencyTypes", "DanceMoves", "DeathThudLookups", "DeclinedWord",
    "DeclinedWordCases", "DestructibleModelData", "DungeonEncounter", "DungeonMap", "DungeonMapChunk",
    "DurabilityCosts", "DurabilityQuality", "EmotesText", "EmotesTextData", "EmotesTextSound", "EnvironmentalDamage",
    "Exhaustion", "Faction", "FactionGroup", "FactionTemplate", "FileData", "FootprintTextures",
    "FootstepTerrainLookup", "GameObjectArtKit", "GameObjectDisplayInfo", "GameTables", "GameTips", "GemProperties",
    "GlyphProperties", "GlyphSlot", "GMSurveyAnswers", "GMSurveyCurrentSurvey", "GMSurveyQuestions",
    "GMSurveySurveys", "GMTicketCategory", "GroundEffectDoodad", "GroundEffectTexture", "gtBarberShopCostBase",
    "gtChanceToMeleeCrit", "gtChanceToMeleeCritBase", "gtChanceToSpellCrit", "gtChanceToSpellCritBase",
    "gtCombatRatings", "gtNPCManaCostScaler", "gtOCTClassCombatRatingScalar", "gtOCTRegenHP", "gtOCTRegenMP",
    "gtRegenHPPerSpt", "gtRegenMPPerSpt", "HelmetGeosetVisData", "HolidayDescriptions", "HolidayNames", "Holidays",
    "Item", "ItemBagFamily", "ItemClass", "ItemCondExtCosts", "ItemDisplayInfo", "ItemExtendedCost",
    "ItemGroupSounds", "ItemLimitCategory", "ItemPetFood", "ItemPurchaseGroup", "ItemRandomProperties",
    "ItemRandomSuffix", "ItemSet", "ItemSubClass", "ItemSubClassMask", "ItemVisualEffects", "ItemVisuals",
    "Languages", "LanguageWords", "LFGDungeonExpansion", "LFGDungeonGroup", "LFGDungeons", "LightFloatBand",
    "LightIntBand", "LiquidMaterial", "LiquidType", "LoadingScreens", "LoadingScreenTaxiSplines", "Lock", "LockType",
    "MailTemplate", "Map", "MapDifficulty", "Material", "Movie", "MovieFileData", "MovieVariation", "NameGen",
    "NamesProfanity", "NamesReserved", "NPCSounds", "ObjectEffect", "ObjectEffectGroup", "ObjectEffectModifier",
    "ObjectEffectPackage", "ObjectEffectPackageElem", "OverrideSpellData", "Package", "PageTextMaterial",
    "PaperDollItemFrame", "ParticleColor", "PetPersonality", "PowerDisplay", "PVPDifficulty", "QuestFactionReward",
    "QuestInfo", "QuestSort", "QuestXP", "RandPropPoints", "Resistances", "ScalingStatDistribution",
    "ScalingStatValues", "ScreenEffect", "ServerMessages", "SheatheSoundLookups", "SkillCostsData", "SkillLine",
    "SkillLineAbility", "SkillLineCategory", "SkillRaceClassInfo", "SkillTiers", "SoundAmbience", "SoundEmitters",
    "SoundEntries", "SoundEntriesAdvanced", "SoundFilter", "SoundFilterElem", "SoundProviderPreferences",
    "SoundSamplePreferences", "SoundWaterType", "SpamMessages", "Spell", "SpellCastTimes", "SpellCategory",
    "SpellChainEffects", "SpellDescriptionVariables", "SpellDifficulty", "SpellDispelType", "SpellDuration",
    "SpellEffectCameraShakes", "SpellFocusObject", "SpellIcon", "SpellItemEnchantment",
    "SpellItemEnchantmentCondition", "SpellMechanic", "SpellMissile", "SpellMissileMotion", "SpellRadius",
    "SpellRange", "SpellRuneCost", "SpellShapeshiftForm", "SpellVisual", "SpellVisualEffectName", "SpellVisualKit",
    "SpellVisualKitAreaModel", "SpellVisualKitModelAttach", "StableSlotPrices", "Startup_Strings", "Stationery",
    "StringLookups", "SummonProperties", "Talent", "TalentTab", "TaxiNodes", "TaxiPath", "TaxiPathNode",
    "TeamContributionPoints", "TerrainType", "TerrainTypeSounds", "TotemCategory", "TransportAnimation",
    "TransportPhysics", "TransportRotation", "UISoundLookups", "UnitBlood", "UnitBloodLevels", "Vehicle",
    "VehicleSeat", "VehicleUIIndicator", "VehicleUIIndSeat", "VideoHardware", "VocalUISounds", "WeaponImpactSounds",
    "WeaponSwingSounds2", "Weather", "WMOAreaTable", "WorldChunkSounds", "WorldMapArea", "WorldMapContinent",
    "WorldMapOverlay", "WorldMapTransforms", "WorldSafeLocs", "WorldStateUI", "WorldStateZoneSounds",
    "ZoneIntroMusicTable", "ZoneMusic",
  },

  -- The client numbers the rows of these by their place in the file, in a last member of the record that no column fills
  -- (WowClientDB<T>::LoadRecords: SetID when T::NeedIDAssigned). Cfg_Configs and
  -- WorldChunkSounds have a column named ID all the same.
  numbered = {
    "Cfg_Configs", "CharBaseInfo", "CharacterFacialHairStyles", "GameTables", "gtBarberShopCostBase",
    "gtChanceToMeleeCrit", "gtChanceToMeleeCritBase", "gtChanceToSpellCrit", "gtChanceToSpellCritBase",
    "gtCombatRatings", "gtNPCManaCostScaler", "gtOCTRegenHP", "gtOCTRegenMP", "gtRegenHPPerSpt", "gtRegenMPPerSpt",
    "ItemClass", "ItemSubClass", "ItemSubClassMask", "PaperDollItemFrame", "TerrainType", "WorldChunkSounds",
    "WorldStateZoneSounds",
  },

  -- The column that numbers the rows, where the definitions mark none and the client reads its id from one.
  ids = { AttackAnimTypes = "AnimID" },

  -- Columns the definitions only number (Field_<build>_<number>) or name wrong: the name, which is the one the definitions
  -- give the same column of the next layout, held against what the client does with it, and the type of the member in the
  -- client's record. `joins`: the columns after it that are its next elements. A column that is not here keeps what the
  -- definitions say.
  columns = {
    -- The bones: the client plays VehicleEnterAnim on column 36 when a passenger enters (0x0074BE10), and
    -- VehicleRideAnimLoop on column 38 while it rides (0x007489C0), which the definitions call VehicleEnterAnimBone. The
    -- offset of the camera is one vector (0x00759200).
    VehicleSeat = {
      Field_3_3_5_12213_001 = { name = "Flags", type = "int" },
      Field_3_3_5_12213_004 = { name = "EnterPreDelay", type = "float" },
      Field_3_3_5_12213_017 = { name = "ExitPreDelay", type = "float" },
      Field_3_3_5_12213_027 = { name = "PassengerYaw", type = "float" },
      Field_3_3_5_12213_029 = { name = "PassengerRoll", type = "float" },
      Field_3_3_5_12213_034 = { name = "VehicleEnterAnimBone", type = "int" },
      VehicleEnterAnimBone = { name = "VehicleRideAnimLoopBone", type = "int" },
      Field_3_3_5_12213_037 = { name = "VehicleEnterAnimDelay", type = "float" },
      Field_3_3_5_12213_038 = { name = "VehicleExitAnimDelay", type = "float" },
      Field_3_3_5_12213_041 = { name = "ExitUISoundID", type = "int" },
      Field_3_3_5_12213_043 = { name = "FlagsB", type = "int" },
      Field_3_3_5_12213_044 = { name = "CameraEnteringDelay", type = "float" },
      Field_3_3_5_12213_045 = { name = "CameraEnteringDuration", type = "float" },
      Field_3_3_5_12213_046 = { name = "CameraExitingDelay", type = "float" },
      Field_3_3_5_12213_047 = { name = "CameraExitingDuration", type = "float" },
      Field_3_3_5_12213_048 = { name = "CameraOffset", type = "float", joins = { "Field_3_3_5_12213_049", "Field_3_3_5_12213_050" } },
      Field_3_3_5_12213_051 = { name = "CameraPosChaseRate", type = "float" },
      Field_3_3_5_12213_052 = { name = "CameraFacingChaseRate", type = "float" },
      Field_3_3_5_12213_053 = { name = "CameraEnteringZoom", type = "float" },
      Field_3_3_5_12213_054 = { name = "CameraSeatZoomMin", type = "float" },
      Field_3_3_5_12213_055 = { name = "CameraSeatZoomMax", type = "float" },
    },
  },
}
