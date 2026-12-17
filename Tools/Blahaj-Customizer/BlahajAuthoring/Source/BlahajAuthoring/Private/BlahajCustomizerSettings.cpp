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
