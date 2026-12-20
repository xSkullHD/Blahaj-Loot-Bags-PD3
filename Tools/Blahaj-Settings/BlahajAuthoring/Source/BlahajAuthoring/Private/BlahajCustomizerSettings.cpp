#include "BlahajAuthoringLibrary.h"

#include "Framework/Commands/InputChord.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
// PDML's user-defined structs append a GUID to each field name (e.g. UniqueID_14_ABC...).
FProperty* FindField(const UStruct* Type, const TCHAR* Name)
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

UScriptStruct* InnerStruct(FArrayProperty* Array)
{
    const auto* Element = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
    return Element ? Element->Struct.Get() : nullptr;
}

bool WriteText(const UStruct* Type, void* Record, const TCHAR* Name, const FString& Value)
{
    FProperty* Property = FindField(Type, Name);
    if (!Property)
    {
        return false;
    }
    void* Address = Property->ContainerPtrToValuePtr<void>(Record);
    if (auto* AsName = CastField<FNameProperty>(Property))
        AsName->SetPropertyValue(Address, FName(*Value));
    else if (auto* AsString = CastField<FStrProperty>(Property))
        AsString->SetPropertyValue(Address, Value);
    else if (auto* AsText = CastField<FTextProperty>(Property))
        AsText->SetPropertyValue(Address, FText::FromString(Value));
    else
        return false;
    return true;
}

FString ReadName(const UStruct* Type, const void* Record, const TCHAR* Name)
{
    FProperty* Property = FindField(Type, Name);
    if (auto* AsName = CastField<FNameProperty>(Property))
        return AsName->GetPropertyValue_InContainer(Record).ToString();
    if (auto* AsString = CastField<FStrProperty>(Property))
        return AsString->GetPropertyValue_InContainer(Record);
    return FString();
}

FString ActorPath(FProperty* Property, const void* Record)
{
    if (auto* Soft = CastField<FSoftClassProperty>(Property))
        return Soft->GetPropertyValue_InContainer(Record).ToSoftObjectPath().ToString();
    if (auto* Hard = CastField<FClassProperty>(Property))
    {
        UObject* Class = Hard->GetObjectPropertyValue_InContainer(Record);
        return Class ? Class->GetPathName() : FString();
    }
    return FString();
}

bool WriteActor(FProperty* Property, void* Record, UClass* Actor)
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

bool SpawnImmediately(FProperty* Property, void* Record)
{
    if (auto* Enum = CastField<FEnumProperty>(Property))
    {
        const int64 Value = Enum->GetEnum()->GetValueByNameString(TEXT("NewEnumerator0"));
        if (Value == INDEX_NONE)
            return false;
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
}

FString UBlahajAuthoringLibrary::RegisterCustomizerSettings(UObject* Metadata, UClass* ActorClass)
{
    if (!IsValid(Metadata) || !IsValid(ActorClass) || !ActorClass->IsChildOf(AActor::StaticClass()))
    {
        return TEXT("PDML metadata or Mod Actor class is invalid.");
    }
    auto* Settings = CastField<FArrayProperty>(FindField(Metadata->GetClass(), TEXT("Settings")));
    auto* Actors = CastField<FArrayProperty>(FindField(Metadata->GetClass(), TEXT("ModActors")));
    UScriptStruct* GroupType = InnerStruct(Settings);
    UScriptStruct* ActorType = InnerStruct(Actors);
    if (!GroupType || !ActorType)
    {
        return TEXT("PDML metadata does not expose Settings and ModActors arrays.");
    }

    // One group with a single keybind row.
    FStructOnScope Group(GroupType);
    void* GroupData = Group.GetStructMemory();
    auto* KeyRows = CastField<FArrayProperty>(FindField(GroupType, TEXT("KeybindSettings")));
    UScriptStruct* KeyType = InnerStruct(KeyRows);
    if (!KeyType || !WriteText(GroupType, GroupData, TEXT("UniqueID"), TEXT("BlahajCustomizer")) ||
        !WriteText(GroupType, GroupData, TEXT("DisplayText"), TEXT("Blahaj Customizer")))
    {
        return TEXT("Could not create the Blahaj settings group.");
    }
    FScriptArrayHelper Rows(KeyRows, KeyRows->ContainerPtrToValuePtr<void>(GroupData));
    void* Row = Rows.GetRawPtr(Rows.AddValue());
    auto* RowIndex = CastField<FIntProperty>(FindField(KeyType, TEXT("RowIndex")));
    auto* Primary = CastField<FStructProperty>(FindField(KeyType, TEXT("DefaultPrimary")));
    if (!RowIndex || !Primary || Primary->Struct != FInputChord::StaticStruct() ||
        !WriteText(KeyType, Row, TEXT("UniqueID"), TEXT("BlahajOpenCustomizer")) ||
        !WriteText(KeyType, Row, TEXT("DisplayText"), TEXT("Open Blahaj Customizer")) ||
        !WriteText(KeyType, Row, TEXT("Description"),
            TEXT("Press this key in a menu or during a heist to open the Blahaj Customizer: pick a finish and "
                 "plush color for every bag type with a live preview. Press it again or click Close to exit.")))
    {
        return TEXT("Could not fill the PDML keybind row.");
    }
    RowIndex->SetPropertyValue_InContainer(Row, 0);
    FInputChord Chord(EKeys::F6);
    Primary->CopyCompleteValue(Primary->ContainerPtrToValuePtr<void>(Row), &Chord);

    // Replace every group Blahaj ever registered.
    const TSet<FString> OldGroups{
        TEXT("BlahajCustomizer"), TEXT("BlahajAppearance"), TEXT("BlahajGlobal"),
        TEXT("BlahajStandardAppearance"), TEXT("BlahajValidatedAppearance"), TEXT("BlahajDyedAppearance"),
        TEXT("BlahajBlueAppearance"), TEXT("BlahajOrangeAppearance"), TEXT("BlahajYellowAppearance"),
        TEXT("BlahajThermiteAppearance"), TEXT("BlahajDegradingAppearance")
    };
    Metadata->Modify();
    FScriptArrayHelper Groups(Settings, Settings->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = Groups.Num() - 1; Index >= 0; --Index)
    {
        if (OldGroups.Contains(ReadName(GroupType, Groups.GetRawPtr(Index), TEXT("UniqueID"))))
        {
            Groups.RemoveValues(Index);
        }
    }
    GroupType->CopyScriptStruct(Groups.GetRawPtr(Groups.AddValue()), GroupData);

    // Swap the Mod Actor.
    FStructOnScope Entry(ActorType);
    void* EntryData = Entry.GetStructMemory();
    FProperty* ClassField = FindField(ActorType, TEXT("ModActorClass"));
    auto* Singleton = CastField<FBoolProperty>(FindField(ActorType, TEXT("bEnsureSingleton")));
    auto* Respawn = CastField<FBoolProperty>(FindField(ActorType, TEXT("bRespawnImmediateSpawn")));
    if (!ClassField || !Singleton || !Respawn || !WriteActor(ClassField, EntryData, ActorClass) ||
        !SpawnImmediately(FindField(ActorType, TEXT("SpawnTiming")), EntryData))
    {
        return TEXT("Could not create the PDML Mod Actor entry.");
    }
    Singleton->SetPropertyValue_InContainer(EntryData, true);
    Respawn->SetPropertyValue_InContainer(EntryData, true);
    FScriptArrayHelper ModActors(Actors, Actors->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = ModActors.Num() - 1; Index >= 0; --Index)
    {
        const FString Path = ActorPath(ClassField, ModActors.GetRawPtr(Index));
        if (Path.StartsWith(TEXT("/Blahaj/")))
        {
            ModActors.RemoveValues(Index);
        }
    }
    ActorType->CopyScriptStruct(ModActors.GetRawPtr(ModActors.AddValue()), EntryData);
    Metadata->MarkPackageDirty();
    return FString();
}

// ---- 1.5: per-bag settings on PDML's own settings page (no custom menu) ----
FString UBlahajAuthoringLibrary::RegisterSimpleSettings(UObject* Metadata, UClass* ActorClass,
    const TArray<FString>& Keys, const TArray<FString>& Labels, const TArray<FString>& FinishNames,
    const TArray<FString>& ColorNames, const TArray<FLinearColor>& CustomDefaults)
{
    if (!IsValid(Metadata) || !IsValid(ActorClass) || !ActorClass->IsChildOf(AActor::StaticClass()) ||
        Keys.IsEmpty() || Keys.Num() != Labels.Num() || FinishNames.IsEmpty() || ColorNames.IsEmpty() ||
        CustomDefaults.Num() != Keys.Num())
    {
        return TEXT("Settings inputs are invalid.");
    }
    auto* Settings = CastField<FArrayProperty>(FindField(Metadata->GetClass(), TEXT("Settings")));
    auto* Actors = CastField<FArrayProperty>(FindField(Metadata->GetClass(), TEXT("ModActors")));
    UScriptStruct* GroupType = InnerStruct(Settings);
    UScriptStruct* ActorType = InnerStruct(Actors);
    if (!GroupType || !ActorType)
    {
        return TEXT("PDML metadata does not expose Settings and ModActors arrays.");
    }
    auto* ChoiceRows = CastField<FArrayProperty>(FindField(GroupType, TEXT("ChoiceSettings")));
    auto* ColorRows = CastField<FArrayProperty>(FindField(GroupType, TEXT("ColorSettings")));
    UScriptStruct* ChoiceType = InnerStruct(ChoiceRows);
    UScriptStruct* ColorType = InnerStruct(ColorRows);
    auto* Choices = ChoiceType ? CastField<FArrayProperty>(FindField(ChoiceType, TEXT("Choices"))) : nullptr;
    auto* ColorDefault = ColorType ? CastField<FStructProperty>(FindField(ColorType, TEXT("DefaultValue"))) : nullptr;
    if (!ChoiceType || !ColorType || !Choices || !ColorDefault || ColorDefault->Struct != TBaseStructure<FLinearColor>::Get())
    {
        return TEXT("PDML settings groups do not expose choice and color rows.");
    }

    auto Row = [](UScriptStruct* Type, void* Record, const FString& Id, const FString& Label,
                  const FString& Description, int32 Index)
    {
        auto* RowIndex = CastField<FIntProperty>(FindField(Type, TEXT("RowIndex")));
        if (!RowIndex || !WriteText(Type, Record, TEXT("UniqueID"), Id) ||
            !WriteText(Type, Record, TEXT("DisplayText"), Label) ||
            !WriteText(Type, Record, TEXT("Description"), Description))
        {
            return false;
        }
        RowIndex->SetPropertyValue_InContainer(Record, Index);
        return true;
    };

    TArray<TUniquePtr<FStructOnScope>> NewGroups;
    for (int32 Bag = 0; Bag < Keys.Num(); ++Bag)
    {
        const FString Prefix = TEXT("Blahaj") + Keys[Bag];
        auto Group = MakeUnique<FStructOnScope>(GroupType);
        void* GroupData = Group->GetStructMemory();
        if (!WriteText(GroupType, GroupData, TEXT("UniqueID"), Prefix) ||
            !WriteText(GroupType, GroupData, TEXT("DisplayText"), Labels[Bag]))
        {
            return TEXT("Could not create a bag settings group.");
        }
        FScriptArrayHelper ChoiceArray(ChoiceRows, ChoiceRows->ContainerPtrToValuePtr<void>(GroupData));
        auto AddChoice = [&](const FString& Id, const FString& Label, const FString& Description, int32 Index,
                             const TArray<FString>& Options)
        {
            void* Record = ChoiceArray.GetRawPtr(ChoiceArray.AddValue());
            if (!Row(ChoiceType, Record, Id, Label, Description, Index))
            {
                return false;
            }
            FScriptArrayHelper List(Choices, Choices->ContainerPtrToValuePtr<void>(Record));
            List.EmptyValues();
            for (const FString& Option : Options)
            {
                void* Element = List.GetRawPtr(List.AddValue());
                if (auto* AsName = CastField<FNameProperty>(Choices->Inner))
                    AsName->SetPropertyValue(Element, FName(*Option));
                else if (auto* AsString = CastField<FStrProperty>(Choices->Inner))
                    AsString->SetPropertyValue(Element, Option);
                else if (auto* AsText = CastField<FTextProperty>(Choices->Inner))
                    AsText->SetPropertyValue(Element, FText::FromString(Option));
                else
                    return false;
            }
            return true;
        };
        TArray<FString> Colors{ TEXT("Bag Default") };
        Colors.Append(ColorNames);
        Colors.Add(TEXT("Custom Color"));
        const TArray<FString> Eyes{ TEXT("None"), TEXT("Heart"), TEXT("Starry") };
        if (!AddChoice(Prefix + TEXT("Finish"), TEXT("Finish"),
                TEXT("The pattern on this bag. Original Plush uses the Plush Color below."), 0, FinishNames) ||
            !AddChoice(Prefix + TEXT("ColorPreset"), TEXT("Plush Color"),
                TEXT("Color for Original Plush. Choose Custom Color to use the color picker below."), 1, Colors) ||
            !AddChoice(Prefix + TEXT("Eyes"), TEXT("Eyes"), TEXT("Replace the shark's eyes with hearts or stars."), 3, Eyes))
        {
            return TEXT("Could not fill the choice settings.");
        }
        // PDML's color row has its own picker, hex box and paste button.
        FScriptArrayHelper ColorArray(ColorRows, ColorRows->ContainerPtrToValuePtr<void>(GroupData));
        void* Custom = ColorArray.GetRawPtr(ColorArray.AddValue());
        if (!Row(ColorType, Custom, Prefix + TEXT("CustomColor"), TEXT("Custom Color"),
                TEXT("Pick any color or paste a hex code. Used when Plush Color is set to Custom Color."), 2))
        {
            return TEXT("Could not fill the custom color setting.");
        }
        ColorDefault->CopyCompleteValue(ColorDefault->ContainerPtrToValuePtr<void>(Custom), &CustomDefaults[Bag]);
        NewGroups.Add(MoveTemp(Group));
    }

    // Replace every group Blahaj ever registered, then add the new ones.
    Metadata->Modify();
    FScriptArrayHelper Groups(Settings, Settings->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = Groups.Num() - 1; Index >= 0; --Index)
    {
        if (ReadName(GroupType, Groups.GetRawPtr(Index), TEXT("UniqueID")).StartsWith(TEXT("Blahaj")))
        {
            Groups.RemoveValues(Index);
        }
    }
    for (const auto& Group : NewGroups)
    {
        GroupType->CopyScriptStruct(Groups.GetRawPtr(Groups.AddValue()), Group->GetStructMemory());
    }

    FStructOnScope Entry(ActorType);
    void* EntryData = Entry.GetStructMemory();
    FProperty* ClassField = FindField(ActorType, TEXT("ModActorClass"));
    auto* Singleton = CastField<FBoolProperty>(FindField(ActorType, TEXT("bEnsureSingleton")));
    auto* Respawn = CastField<FBoolProperty>(FindField(ActorType, TEXT("bRespawnImmediateSpawn")));
    if (!ClassField || !Singleton || !Respawn || !WriteActor(ClassField, EntryData, ActorClass) ||
        !SpawnImmediately(FindField(ActorType, TEXT("SpawnTiming")), EntryData))
    {
        return TEXT("Could not create the PDML Mod Actor entry.");
    }
    Singleton->SetPropertyValue_InContainer(EntryData, true);
    Respawn->SetPropertyValue_InContainer(EntryData, true);
    FScriptArrayHelper ModActors(Actors, Actors->ContainerPtrToValuePtr<void>(Metadata));
    for (int32 Index = ModActors.Num() - 1; Index >= 0; --Index)
    {
        // Remove our old entries and empty ones left behind by deleted actors.
        const FString Existing = ActorPath(ClassField, ModActors.GetRawPtr(Index));
        if (Existing.IsEmpty() || Existing.StartsWith(TEXT("/Blahaj/")))
        {
            ModActors.RemoveValues(Index);
        }
    }
    ActorType->CopyScriptStruct(ModActors.GetRawPtr(ModActors.AddValue()), EntryData);
    Metadata->MarkPackageDirty();
    return FString();
}
