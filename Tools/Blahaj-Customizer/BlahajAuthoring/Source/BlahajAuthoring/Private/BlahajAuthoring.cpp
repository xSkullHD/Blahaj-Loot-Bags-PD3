#include "BlahajAuthoringLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "GameFramework/Actor.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_Self.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialParameterCollection.h"
#include "Modules/ModuleManager.h"
#include "UObject/Package.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, BlahajAuthoring)

namespace
{
const TCHAR* CollectionPackage = TEXT("/Blahaj/Materials/MPC_BlahajLootDetail");
const TCHAR* ActorPackage = TEXT("/Blahaj/BP_BlahajLootDetail");

UEdGraphPin* FindPin(UEdGraphNode* Node, EEdGraphPinDirection Direction, FName Name)
{
    for (UEdGraphPin* Pin : Node->Pins)
    {
        if (Pin->Direction == Direction && Pin->PinName == Name)
        {
            return Pin;
        }
    }
    UE_LOG(LogTemp, Error, TEXT("Blahaj: Missing pin %s on %s"), *Name.ToString(), *Node->GetName());
    return nullptr;
}

template <typename T>
T* AddNode(UEdGraph* Graph, int32 X, int32 Y)
{
    T* Node = NewObject<T>(Graph);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->NodePosX = X;
    Node->NodePosY = Y;
    return Node;
}

UK2Node_CallFunction* AddCall(UEdGraph* Graph, UFunction* Function, int32 X, int32 Y)
{
    UK2Node_CallFunction* Node = AddNode<UK2Node_CallFunction>(Graph, X, Y);
    Node->SetFromFunction(Function);
    Node->AllocateDefaultPins();
    return Node;
}

bool Connect(UEdGraphPin* Source, UEdGraphPin* Destination)
{
    if (!Source || !Destination)
    {
        return false;
    }
    const auto* Schema = GetDefault<UEdGraphSchema_K2>();
    if (!Schema->TryCreateConnection(Source, Destination))
    {
        UE_LOG(LogTemp, Error, TEXT("Blahaj: Cannot connect %s to %s"),
            *Source->PinName.ToString(), *Destination->PinName.ToString());
        return false;
    }
    return true;
}

bool SetLiteral(UEdGraphNode* Node, FName Name, const FString& Value)
{
    UEdGraphPin* Pin = FindPin(Node, EGPD_Input, Name);
    if (!Pin)
    {
        return false;
    }
    GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*Pin, Value);
    return Pin->DefaultValue == Value;
}

bool WireSetting(UEdGraph* Graph, UEdGraphPin* Start, UK2Node_CallFunction* Category,
    UEdGraphPin* Self, UFunction* GetterFunction, FName SettingId, UFunction* SetterFunction,
    FName Parameter, UMaterialParameterCollection* Collection, int32 Y)
{
    auto* Getter = AddCall(Graph, GetterFunction, 600, Y);
    auto* Branch = AddNode<UK2Node_IfThenElse>(Graph, 950, Y);
    Branch->AllocateDefaultPins();
    auto* Setter = AddCall(Graph, SetterFunction, 1250, Y);
    if (!SetLiteral(Getter, TEXT("UniqueName"), SettingId.ToString()) ||
        !SetLiteral(Setter, TEXT("ParameterName"), Parameter.ToString()) ||
        !Connect(FindPin(Category, EGPD_Output, TEXT("CategoryName")),
            FindPin(Getter, EGPD_Input, TEXT("ConfigName"))))
    {
        return false;
    }
    // Blueprint function libraries may expose a hidden world-context pin.
    if (UEdGraphPin* Context = Getter->FindPin(TEXT("__WorldContext"), EGPD_Input))
    {
        if (!Connect(Self, Context))
        {
            return false;
        }
    }
    if (UEdGraphPin* Exec = Getter->FindPin(UEdGraphSchema_K2::PN_Execute, EGPD_Input))
    {
        if (!Connect(Start, Exec))
        {
            return false;
        }
        Start = FindPin(Getter, EGPD_Output, UEdGraphSchema_K2::PN_Then);
    }
    auto* CollectionPin = FindPin(Setter, EGPD_Input, TEXT("Collection"));
    if (!CollectionPin)
    {
        return false;
    }
    GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*CollectionPin, Collection);
    return Connect(Self, FindPin(Setter, EGPD_Input, TEXT("WorldContextObject")))
        && CollectionPin->DefaultObject == Collection
        && Connect(Start, Branch->GetExecPin())
        && Connect(FindPin(Getter, EGPD_Output, TEXT("Successful")), Branch->GetConditionPin())
        && Connect(FindPin(Branch, EGPD_Output, UEdGraphSchema_K2::PN_Then),
            FindPin(Setter, EGPD_Input, UEdGraphSchema_K2::PN_Execute))
        && Connect(FindPin(Getter, EGPD_Output, TEXT("Value")), FindPin(Setter, EGPD_Input, TEXT("ParameterValue")));
}

UEdGraphPin* WireDefault(UEdGraph* Graph, UEdGraphPin* Start, UK2Node_CallFunction* Category,
    UEdGraphPin* Self, UFunction* Setter, const FString& Id, const FString& Value, bool bColor, int32 Y)
{
    auto* Call = AddCall(Graph, Setter, 3000, Y);
    if (!SetLiteral(Call, TEXT("UniqueName"), Id) ||
        !Connect(FindPin(Category, EGPD_Output, TEXT("CategoryName")), FindPin(Call, EGPD_Input, TEXT("ConfigName"))) ||
        !Connect(Start, Call->GetExecPin()))
    {
        return nullptr;
    }
    if (auto* Context = Call->FindPin(TEXT("__WorldContext"), EGPD_Input); Context && !Connect(Self, Context))
    {
        return nullptr;
    }
    for (UEdGraphPin* Pin : Call->Pins)
    {
        const auto& Type = Pin->PinType;
        const bool bMatches = bColor
            ? Type.PinCategory == UEdGraphSchema_K2::PC_Struct && Type.PinSubCategoryObject == TBaseStructure<FLinearColor>::Get()
            : Type.PinCategory == UEdGraphSchema_K2::PC_Int || Type.PinCategory == UEdGraphSchema_K2::PC_Int64;
        if (Pin->Direction == EGPD_Input && bMatches)
        {
            GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue(*Pin, Value);
            return FindPin(Call, EGPD_Output, UEdGraphSchema_K2::PN_Then);
        }
    }
    return nullptr;
}
}

UMaterialParameterCollection* UBlahajAuthoringLibrary::CreateFinishCollection(
    const TArray<FString>& Keys, const TArray<FLinearColor>& Tints)
{
    if (Keys.IsEmpty() || Keys.Num() != Tints.Num() ||
        LoadObject<UObject>(nullptr, TEXT("/Blahaj/Materials/MPC_BlahajLootDetail.MPC_BlahajLootDetail")))
    {
        return nullptr;
    }
    UPackage* Package = CreatePackage(CollectionPackage);
    auto* Collection = NewObject<UMaterialParameterCollection>(Package, TEXT("MPC_BlahajLootDetail"),
        RF_Public | RF_Standalone | RF_Transactional);
    Collection->ScalarParameters.AddDefaulted_GetRef().ParameterName = TEXT("HeartEyes");
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        auto& Finish = Collection->ScalarParameters.AddDefaulted_GetRef();
        Finish.ParameterName = FName(Keys[Index] + TEXT("Finish"));
        auto& Tint = Collection->VectorParameters.AddDefaulted_GetRef();
        Tint.ParameterName = FName(Keys[Index] + TEXT("Color"));
        Tint.DefaultValue = Tints[Index];
    }
    Collection->PostEditChange();
    FAssetRegistryModule::AssetCreated(Collection);
    Collection->MarkPackageDirty();
    return Collection;
}

FString UBlahajAuthoringLibrary::CreateFinishActor(UMaterialParameterCollection* Collection, const FString& ModName,
    const TArray<FString>& Keys, const TArray<FLinearColor>& Tints)
{
    auto* Parent = LoadClass<AActor>(nullptr, TEXT("/PDML/Blueprints/ModActorBase.ModActorBase_C"));
    auto* Settings = LoadClass<UObject>(nullptr,
        TEXT("/PDML/Blueprints/Settings/BPFL_PDML_Settings.BPFL_PDML_Settings_C"));
    UFunction* CategoryFunction = Settings ? Settings->FindFunctionByName(TEXT("GetCategoryNameFromModName")) : nullptr;
    UFunction* Choice = Settings ? Settings->FindFunctionByName(TEXT("GetChoiceSettingValue")) : nullptr;
    UFunction* Color = Settings ? Settings->FindFunctionByName(TEXT("GetColorSettingValue")) : nullptr;
    UFunction* SetChoice = Settings ? Settings->FindFunctionByName(TEXT("SetChoiceSetting")) : nullptr;
    UFunction* SetColor = Settings ? Settings->FindFunctionByName(TEXT("SetColorSettingValue")) : nullptr;
    if (!Collection || !Parent || !CategoryFunction || !Choice || !Color || !SetChoice || !SetColor ||
        Keys.Num() != Tints.Num())
    {
        return TEXT("PDML parent or settings functions could not be loaded.");
    }
    if (LoadObject<UObject>(nullptr, TEXT("/Blahaj/BP_BlahajLootDetail.BP_BlahajLootDetail")))
    {
        return TEXT("BP_BlahajLootDetail already exists.");
    }
    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(ActorPackage),
        TEXT("BP_BlahajLootDetail"), BPTYPE_Normal);
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    if (!Graph)
    {
        return TEXT("Could not create the Mod Actor event graph.");
    }
    UK2Node_Event* Tick = nullptr;
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        auto* Event = Cast<UK2Node_Event>(Node);
        if (Event && Event->EventReference.GetMemberName() == FName(TEXT("ReceiveTick")))
        {
            Tick = Event;
            break;
        }
    }
    if (!Tick)
    {
        Tick = AddNode<UK2Node_Event>(Graph, 0, 0);
        Tick->EventReference.SetExternalMember(TEXT("ReceiveTick"), AActor::StaticClass());
        Tick->bOverrideFunction = true;
        Tick->AllocateDefaultPins();
    }
    Tick->SetEnabledState(ENodeEnabledState::Enabled);
    auto* Self = AddNode<UK2Node_Self>(Graph, 0, 370);
    Self->AllocateDefaultPins();
    auto* SelfPin = FindPin(Self, EGPD_Output, UEdGraphSchema_K2::PN_Self);
    auto* Sequence = AddNode<UK2Node_ExecutionSequence>(Graph, 270, 0);
    Sequence->AllocateDefaultPins();
    auto* Category = AddCall(Graph, CategoryFunction, 310, 360);
    auto* ScalarSetter = UKismetMaterialLibrary::StaticClass()->FindFunctionByName(TEXT("SetScalarParameterValue"));
    auto* ColorSetter = UKismetMaterialLibrary::StaticClass()->FindFunctionByName(TEXT("SetVectorParameterValue"));
    UEdGraphPin* Start = FindPin(Tick, EGPD_Output, UEdGraphSchema_K2::PN_Then);
    if (UEdGraphPin* Exec = Category->FindPin(UEdGraphSchema_K2::PN_Execute, EGPD_Input))
    {
        if (!Connect(Start, Exec))
        {
            return TEXT("Could not execute the PDML category lookup.");
        }
        Start = FindPin(Category, EGPD_Output, UEdGraphSchema_K2::PN_Then);
    }
    if (Keys.IsEmpty() || !ScalarSetter || !ColorSetter ||
        !SetLiteral(Category, TEXT("ModName"), ModName) ||
        !Connect(Start, Sequence->GetExecPin()))
    {
        return TEXT("Could not wire the PDML settings graph.");
    }
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        const FString Finish = Keys[Index] + TEXT("Finish");
        const FString ColorKey = Keys[Index] + TEXT("Color");
        const FString FinishId = TEXT("Blahaj") + Keys[Index] + TEXT("DetailFinish");
        const FString ColorId = TEXT("Blahaj") + ColorKey;
        if (Index > 0)
        {
            Sequence->AddInputPin();
            Sequence->AddInputPin();
        }
        if (!WireSetting(Graph, Sequence->GetThenPinGivenIndex(Index * 2), Category, SelfPin, Choice,
                FName(FinishId), ScalarSetter, FName(Finish), Collection, Index * 900) ||
            !WireSetting(Graph, Sequence->GetThenPinGivenIndex(Index * 2 + 1), Category, SelfPin, Color,
                FName(ColorId), ColorSetter, FName(ColorKey), Collection, Index * 900 + 450))
        {
            return FString::Printf(TEXT("Could not wire PDML settings for %s. Inspect the editor log."), *Keys[Index]);
        }
    }
    Sequence->AddInputPin();
    const int32 SizeIndex = Keys.Num() * 2;
    if (!WireSetting(Graph, Sequence->GetThenPinGivenIndex(SizeIndex), Category, SelfPin, Choice,
            TEXT("BlahajHeartEyes"), ScalarSetter, TEXT("HeartEyes"), Collection, SizeIndex * 450))
    {
        return TEXT("Could not wire Heart Eyes.");
    }
    Sequence->AddInputPin();
    auto* Reset = AddCall(Graph, Choice, 2000, 0);
    auto* Compare = AddCall(Graph, UKismetMathLibrary::StaticClass()->FindFunctionByName(TEXT("EqualEqual_IntInt")), 2310, 100);
    auto* And = AddCall(Graph, UKismetMathLibrary::StaticClass()->FindFunctionByName(TEXT("BooleanAND")), 2520, 100);
    auto* ResetBranch = AddNode<UK2Node_IfThenElse>(Graph, 2740, 0);
    ResetBranch->AllocateDefaultPins();
    UEdGraphPin* ResetStart = Sequence->GetThenPinGivenIndex(SizeIndex + 1);
    if (auto* Exec = Reset->GetExecPin())
    {
        if (!Connect(ResetStart, Exec))
        {
            return TEXT("Could not read the reset setting.");
        }
        ResetStart = FindPin(Reset, EGPD_Output, UEdGraphSchema_K2::PN_Then);
    }
    if (auto* Context = Reset->FindPin(TEXT("__WorldContext"), EGPD_Input); Context && !Connect(SelfPin, Context))
    {
        return TEXT("Could not connect the reset world context.");
    }
    if (!SetLiteral(Reset, TEXT("UniqueName"), TEXT("BlahajResetAll")) ||
        !SetLiteral(Compare, TEXT("B"), TEXT("1")) ||
        !Connect(FindPin(Category, EGPD_Output, TEXT("CategoryName")), FindPin(Reset, EGPD_Input, TEXT("ConfigName"))) ||
        !Connect(FindPin(Reset, EGPD_Output, TEXT("Value")), FindPin(Compare, EGPD_Input, TEXT("A"))) ||
        !Connect(FindPin(Compare, EGPD_Output, TEXT("ReturnValue")), FindPin(And, EGPD_Input, TEXT("A"))) ||
        !Connect(FindPin(Reset, EGPD_Output, TEXT("Successful")), FindPin(And, EGPD_Input, TEXT("B"))) ||
        !Connect(FindPin(And, EGPD_Output, TEXT("ReturnValue")), ResetBranch->GetConditionPin()) ||
        !Connect(ResetStart, ResetBranch->GetExecPin()))
    {
        return TEXT("Could not wire Reset All.");
    }
    UEdGraphPin* Next = FindPin(ResetBranch, EGPD_Output, UEdGraphSchema_K2::PN_Then);
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        const FString Prefix = TEXT("Blahaj") + Keys[Index];
        Next = WireDefault(Graph, Next, Category, SelfPin, SetChoice, Prefix + TEXT("DetailFinish"), TEXT("0"), false, Index * 500);
        Next = WireDefault(Graph, Next, Category, SelfPin, SetColor, Prefix + TEXT("Color"), Tints[Index].ToString(), true, Index * 500 + 250);
        if (!Next)
        {
            return TEXT("Could not wire a bag appearance default.");
        }
    }
    Next = WireDefault(Graph, Next, Category, SelfPin, SetChoice, TEXT("BlahajHeartEyes"), TEXT("0"), false, Keys.Num() * 500);
    if (!Next || !WireDefault(Graph, Next, Category, SelfPin, SetChoice, TEXT("BlahajResetAll"), TEXT("0"), false, Keys.Num() * 500 + 250))
    {
        return TEXT("Could not wire the global defaults.");
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    if (Blueprint->Status == BS_Error || !Blueprint->GeneratedClass)
    {
        return TEXT("The generated PDML Blueprint did not compile.");
    }
    auto* Defaults = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
    Defaults->PrimaryActorTick.bCanEverTick = true;
    Defaults->PrimaryActorTick.bStartWithTickEnabled = true;
    Defaults->PrimaryActorTick.TickInterval = 0.5f;
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return FString();
}
