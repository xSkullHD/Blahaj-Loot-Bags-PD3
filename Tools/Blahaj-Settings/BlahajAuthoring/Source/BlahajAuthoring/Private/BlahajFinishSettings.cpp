#include "BlahajAuthoringLibrary.h"

#include "GameFramework/Actor.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
FProperty* Field(const UStruct* Type, const TCHAR* Name)
{
    if (FProperty* Exact = FindFProperty<FProperty>(Type, Name))
    {
        return Exact;
    }
    const FString Prefix = FString(Name) + TEXT("_");
    FProperty* Match = nullptr;
    for (TFieldIterator<FProperty> It(Type); It; ++It)
    {
        if (It->GetName().StartsWith(Prefix))
        {
            if (Match)
            {
                return nullptr;
            }
            Match = *It;
        }
    }
    return Match;
}

UScriptStruct* ElementType(FArrayProperty* Array)
{
    const auto* Element = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
    return Element ? Element->Struct.Get() : nullptr;
}

bool WriteString(FProperty* Property, void* Address, const TCHAR* Value)
{
    if (auto* Name = CastField<FNameProperty>(Property))
    {
        Name->SetPropertyValue(Address, FName(Value));
    }
    else if (auto* String = CastField<FStrProperty>(Property))
    {
        String->SetPropertyValue(Address, Value);
    }
    else if (auto* Text = CastField<FTextProperty>(Property))
    {
        Text->SetPropertyValue(Address, FText::FromString(Value));
    }
    else
    {
        return false;
    }
    return true;
}

bool WriteString(const UStruct* Type, void* Record, const TCHAR* Name, const TCHAR* Value)
{
    FProperty* Property = Field(Type, Name);
    return Property && WriteString(Property, Property->ContainerPtrToValuePtr<void>(Record), Value);
}

bool Identify(const UStruct* Type, void* Record, const TCHAR* Id, const TCHAR* Label)
{
    return WriteString(Type, Record, TEXT("UniqueID"), Id)
        && WriteString(Type, Record, TEXT("DisplayText"), Label);
}

bool Describe(const UStruct* Type, void* Record, const TCHAR* Description, int32 Row)
{
    auto* Index = CastField<FIntProperty>(Field(Type, TEXT("RowIndex")));
    if (!Index || !WriteString(Type, Record, TEXT("Description"), Description))
    {
        return false;
    }
    Index->SetPropertyValue_InContainer(Record, Row);
    return true;
}

bool SpawnImmediately(FProperty* Property, void* Record)
{
    if (auto* Enum = CastField<FEnumProperty>(Property))
    {
        const int64 Value = Enum->GetEnum()->GetValueByNameString(TEXT("NewEnumerator0"));
        if (Value == INDEX_NONE)
        {
            return false;
        }
        Enum->GetUnderlyingProperty()->SetIntPropertyValue(Enum->ContainerPtrToValuePtr<void>(Record), Value);
        return true;
    }
    if (auto* Byte = CastField<FByteProperty>(Property); Byte && Byte->Enum)
    {
        const int64 Value = Byte->Enum->GetValueByNameString(TEXT("NewEnumerator0"));
        if (Value >= 0 && Value <= MAX_uint8)
        {
            Byte->SetPropertyValue_InContainer(Record, static_cast<uint8>(Value));
            return true;
        }
    }
    return false;
}

bool WriteActorClass(FProperty* Property, void* Record, UClass* Actor)
{
    if (auto* Hard = CastField<FClassProperty>(Property); Hard && Actor->IsChildOf(Hard->MetaClass))
    {
        Hard->SetObjectPropertyValue_InContainer(Record, Actor);
        return true;
    }
    if (auto* Soft = CastField<FSoftClassProperty>(Property); Soft && Actor->IsChildOf(Soft->MetaClass))
    {
        Soft->SetPropertyValue_InContainer(Record, FSoftObjectPtr(Actor));
        return true;
    }
    return false;
}
bool IsBlahajFinishActor(FProperty* Property, const void* Record)
{
    const auto IsLegacy = [](const FString& Path) {
        return Path == TEXT("/Blahaj/BP_BlahajFinishes.BP_BlahajFinishes_C") ||
            Path == TEXT("/Blahaj/BP_BlahajBagAppearance.BP_BlahajBagAppearance_C") ||
            Path == TEXT("/Blahaj/BP_BlahajLootBags.BP_BlahajLootBags_C") ||
            Path == TEXT("/Blahaj/BP_BlahajLootFinishes.BP_BlahajLootFinishes_C") ||
            Path == TEXT("/Blahaj/BP_BlahajLootDetail.BP_BlahajLootDetail_C");
    };
    if (auto* Soft = CastField<FSoftClassProperty>(Property))
    {
        return IsLegacy(Soft->GetPropertyValue_InContainer(Record).ToSoftObjectPath().ToString());
    }
    if (auto* Hard = CastField<FClassProperty>(Property))
    {
        UObject* Class = Hard->GetObjectPropertyValue_InContainer(Record);
        return Class && IsLegacy(Class->GetPathName());
    }
    return false;
}

}

FString UBlahajAuthoringLibrary::RegisterFinishSettings(UObject* Metadata, UClass* ActorClass,
    const TArray<FString>& Keys, const TArray<FString>& Labels, const TArray<FLinearColor>& Tints)
{
    if (Keys.IsEmpty() || Keys.Num() != Labels.Num() || Keys.Num() != Tints.Num() ||
        !IsValid(Metadata) || !IsValid(ActorClass) || !ActorClass->IsChildOf(AActor::StaticClass()))
    {
        return TEXT("PDML metadata or Mod Actor class is invalid.");
    }
    auto* Settings = CastField<FArrayProperty>(Field(Metadata->GetClass(), TEXT("Settings")));
    auto* Actors = CastField<FArrayProperty>(Field(Metadata->GetClass(), TEXT("ModActors")));
    UScriptStruct* GroupType = ElementType(Settings);
    UScriptStruct* ActorType = ElementType(Actors);
    if (!GroupType || !ActorType)
    {
        return TEXT("PDML metadata does not expose Settings and ModActors struct arrays.");
    }

    const auto* GroupId = CastField<FNameProperty>(Field(GroupType, TEXT("UniqueID")));
    TArray<TUniquePtr<FStructOnScope>> PendingGroups;
    auto Global = MakeUnique<FStructOnScope>(GroupType);
    void* GlobalData = Global->GetStructMemory();
    auto* GlobalRows = CastField<FArrayProperty>(Field(GroupType, TEXT("ChoiceSettings")));
    UScriptStruct* GlobalChoiceType = ElementType(GlobalRows);
    auto* GlobalOptions = GlobalChoiceType ? CastField<FArrayProperty>(Field(GlobalChoiceType, TEXT("Choices"))) : nullptr;
    if (!GlobalOptions || !Identify(GroupType, GlobalData, TEXT("BlahajGlobal"), TEXT("Global")))
    {
        return TEXT("Could not initialize the global settings group.");
    }
    FScriptArrayHelper GlobalChoices(GlobalRows, GlobalRows->ContainerPtrToValuePtr<void>(GlobalData));
    auto AddGlobalChoice = [&](const TCHAR* Id, const TCHAR* Label, const TCHAR* Description,
                               const TCHAR* First, const TCHAR* Second, int32 Row)
    {
        void* Record = GlobalChoices.GetRawPtr(GlobalChoices.AddValue());
        FScriptArrayHelper Options(GlobalOptions, GlobalOptions->ContainerPtrToValuePtr<void>(Record));
        Options.EmptyValues();
        return Identify(GlobalChoiceType, Record, Id, Label) && Describe(GlobalChoiceType, Record, Description, Row)
            && WriteString(GlobalOptions->Inner, Options.GetRawPtr(Options.AddValue()), First)
            && WriteString(GlobalOptions->Inner, Options.GetRawPtr(Options.AddValue()), Second);
    };
    if (!AddGlobalChoice(TEXT("BlahajHeartEyes"), TEXT("Heart Eyes"),
            TEXT("Replaces the shark eyes with red hearts on every finish."), TEXT("Off"), TEXT("On"), 0) ||
        !AddGlobalChoice(TEXT("BlahajResetAll"), TEXT("Reset All Blahaj Settings"),
            TEXT("Restores finishes, colors and Heart Eyes when you resume the game."),
            TEXT("Keep Settings"), TEXT("Reset All"), 1))
    {
        return TEXT("Could not add the global size and reset controls.");
    }
    PendingGroups.Add(MoveTemp(Global));
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        auto GroupData = MakeUnique<FStructOnScope>(GroupType);
        void* Group = GroupData->GetStructMemory();
        const FString Prefix = TEXT("Blahaj") + Keys[Index];
        const FString& BagLabel = Labels[Index];
        auto* ChoiceRows = CastField<FArrayProperty>(Field(GroupType, TEXT("ChoiceSettings")));
        auto* ColorRows = CastField<FArrayProperty>(Field(GroupType, TEXT("ColorSettings")));
        UScriptStruct* ChoiceType = ElementType(ChoiceRows);
        UScriptStruct* ColorType = ElementType(ColorRows);
        if (!ChoiceType || !ColorType || !GroupId ||
            !Identify(GroupType, Group, *(Prefix + TEXT("Appearance")), *BagLabel))
        {
            return TEXT("Could not initialize the PDML settings group.");
        }

        FScriptArrayHelper ChoiceArray(ChoiceRows, ChoiceRows->ContainerPtrToValuePtr<void>(Group));
        void* Choice = ChoiceArray.GetRawPtr(ChoiceArray.AddValue());
        auto* Choices = CastField<FArrayProperty>(Field(ChoiceType, TEXT("Choices")));
        if (!Choices || !Identify(ChoiceType, Choice, *(Prefix + TEXT("DetailFinish")), *(BagLabel + TEXT(" Finish"))) ||
            !Describe(ChoiceType, Choice, TEXT("Original Plush uses the color below. Patterns and metals use their own colors."), 0))
        {
            return TEXT("Could not initialize the PDML finish selector.");
        }
        FScriptArrayHelper Options(Choices, Choices->ContainerPtrToValuePtr<void>(Choice));
        Options.EmptyValues();
        // Choice indices match the material shader. DetailFinish uses a new ID for this ordering.
        for (const TCHAR* Label : {
            TEXT("Original Plush"), TEXT("Army Camo"), TEXT("Blue Woodland"),
            TEXT("Digital Army"), TEXT("Arctic Digital"), TEXT("Red Tiger"), TEXT("Blue Tiger"),
            TEXT("Spectrum"), TEXT("Blunt Force"), TEXT("1987"), TEXT("Damascus"), TEXT("Oceanic"), TEXT("Chrome"), TEXT("Gold")
        })
        {
            if (!WriteString(Choices->Inner, Options.GetRawPtr(Options.AddValue()), Label))
            {
                return TEXT("PDML finish choices have an unsupported element type.");
            }
        }

        FScriptArrayHelper ColorArray(ColorRows, ColorRows->ContainerPtrToValuePtr<void>(Group));
        void* Color = ColorArray.GetRawPtr(ColorArray.AddValue());
        auto* Default = CastField<FStructProperty>(Field(ColorType, TEXT("DefaultValue")));
        if (!Default || Default->Struct != TBaseStructure<FLinearColor>::Get() ||
            !Identify(ColorType, Color, *(Prefix + TEXT("Color")), *(BagLabel + TEXT(" Plush Color"))) ||
            !Describe(ColorType, Color, TEXT("Changes the color of Original Plush for this bag type."), 1))
        {
            return TEXT("Could not initialize the PDML plush color picker.");
        }
        Default->CopyCompleteValue(Default->ContainerPtrToValuePtr<void>(Color), &Tints[Index]);

        PendingGroups.Add(MoveTemp(GroupData));
    }

    FStructOnScope ActorData(ActorType);
    void* Entry = ActorData.GetStructMemory();
    auto* Singleton = CastField<FBoolProperty>(Field(ActorType, TEXT("bEnsureSingleton")));
    auto* Respawn = CastField<FBoolProperty>(Field(ActorType, TEXT("bRespawnImmediateSpawn")));
    FProperty* ClassField = Field(ActorType, TEXT("ModActorClass"));
    if (!Singleton || !Respawn || !WriteActorClass(ClassField, Entry, ActorClass) ||
        !SpawnImmediately(Field(ActorType, TEXT("SpawnTiming")), Entry))
    {
        return TEXT("Could not initialize the PDML Mod Actor entry.");
    }
    Singleton->SetPropertyValue_InContainer(Entry, true);
    Respawn->SetPropertyValue_InContainer(Entry, true);

    // Replace previews owned by Blahaj while retaining any unrelated settings.
    const TSet<FName> PreviewIds{
        TEXT("BlahajAppearance"), TEXT("BlahajGlobal"), TEXT("BlahajValidatedAppearance"),
        TEXT("BlahajStandardAppearance"), TEXT("BlahajDyedAppearance"), TEXT("BlahajBlueAppearance"),
        TEXT("BlahajOrangeAppearance"), TEXT("BlahajYellowAppearance"), TEXT("BlahajThermiteAppearance"),
        TEXT("BlahajDegradingAppearance")
    };
    Metadata->Modify();
    if (!WriteString(Metadata->GetClass(), Metadata, TEXT("ModName"), TEXT("Blahaj Loot Bags")))
    {
        return TEXT("Could not set the mod display name.");
    }
    FScriptArrayHelper Groups(Settings, Settings->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = Groups.Num() - 1; Index >= 0; --Index)
    {
        if (PreviewIds.Contains(GroupId->GetPropertyValue_InContainer(Groups.GetRawPtr(Index))))
        {
            Groups.RemoveValues(Index);
        }
    }
    for (const auto& Pending : PendingGroups)
    {
        GroupType->CopyScriptStruct(Groups.GetRawPtr(Groups.AddValue()), Pending->GetStructMemory());
    }
    FScriptArrayHelper ModActors(Actors, Actors->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = ModActors.Num() - 1; Index >= 0; --Index)
    {
        if (IsBlahajFinishActor(ClassField, ModActors.GetRawPtr(Index)))
        {
            ModActors.RemoveValues(Index);
        }
    }
    ActorType->CopyScriptStruct(ModActors.GetRawPtr(ModActors.AddValue()), Entry);
    Metadata->MarkPackageDirty();
    return FString();
}
