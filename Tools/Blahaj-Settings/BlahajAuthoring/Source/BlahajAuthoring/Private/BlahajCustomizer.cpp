#include "BlahajAuthoringLibrary.h"
#include "BlahajGraphBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Commands/InputChord.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_GetArrayItem.h"
#include "K2Node_ComponentBoundEvent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

namespace
{
const TCHAR* SlotName = TEXT("BlahajSettings");
const TCHAR* SaveClassPath = TEXT("/Blahaj/BP_BlahajSave");
const TCHAR* StagePath = TEXT("/Blahaj/UI/BP_BlahajPreviewStage");
const TCHAR* WidgetPath = TEXT("/Blahaj/UI/WBP_BlahajCustomizer");
const TCHAR* HostPath = TEXT("/Blahaj/BP_Blahaj");
const TCHAR* KeybindId = TEXT("BlahajOpenCustomizer");
const FVector StageLocation(0.0, 0.0, 60000.0);

// Palette
const FLinearColor PanelColor(0.0095f, 0.0120f, 0.0200f, 0.975f);
const FLinearColor CardColor(0.0190f, 0.0240f, 0.0390f, 1.0f);
const FLinearColor InsetColor(0.0060f, 0.0080f, 0.0140f, 1.0f);
const FLinearColor ButtonColor(0.0340f, 0.0420f, 0.0640f, 1.0f);
const FLinearColor AccentColor(0.0300f, 0.2900f, 0.8000f, 1.0f);
const FLinearColor AccentText(0.3000f, 0.6200f, 1.0000f, 1.0f);
const FLinearColor DividerColor(0.0300f, 0.0380f, 0.0600f, 1.0f);
const FLinearColor DangerColor(0.2600f, 0.0300f, 0.0450f, 1.0f);
const FLinearColor TextColor(0.93f, 0.95f, 0.98f, 1.0f);
const FLinearColor MutedText(0.33f, 0.38f, 0.47f, 1.0f);

FEdGraphPinType RealPin() { return BlahajPin(UEdGraphSchema_K2::PC_Real, nullptr, UEdGraphSchema_K2::PC_Double); }
FEdGraphPinType ColorPin() { return BlahajPin(UEdGraphSchema_K2::PC_Struct, TBaseStructure<FLinearColor>::Get()); }
FEdGraphPinType StringPin() { return BlahajPin(UEdGraphSchema_K2::PC_String); }
FEdGraphPinType TextPin() { return BlahajPin(UEdGraphSchema_K2::PC_Text); }
FEdGraphPinType BoolPin() { return BlahajPin(UEdGraphSchema_K2::PC_Boolean); }
FEdGraphPinType IntPin() { return BlahajPin(UEdGraphSchema_K2::PC_Int); }
FEdGraphPinType ObjectPin(UClass* Class) { return BlahajPin(UEdGraphSchema_K2::PC_Object, Class); }

bool Exists(const TCHAR* Package)
{
    const FString Name = FPackageName::GetShortName(Package);
    return LoadObject<UObject>(nullptr, *(FString(Package) + TEXT(".") + Name)) != nullptr;
}

FString Joined(const TArray<FString>& Errors)
{
    return FString::Join(Errors, TEXT("\n"));
}

bool Compile(UBlueprint* Blueprint, TArray<FString>& Errors, const TCHAR* Stage)
{
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    if (Blueprint->Status == BS_Error || !Blueprint->GeneratedClass)
    {
        Errors.Add(FString::Printf(TEXT("%s failed to compile (%s). Open it in the editor to see the error."),
            *Blueprint->GetName(), Stage));
        return false;
    }
    return true;
}

void AddVariable(UBlueprint* Blueprint, FName Name, const FEdGraphPinType& Type, const FString& Default = FString())
{
    FBlueprintEditorUtils::AddMemberVariable(Blueprint, Name, Type, Default);
}

// --- MPC helpers usable from any graph ---------------------------------------------------

UEdGraphPin* LiteralName(FBlahajGraph& G, const FString& Name)
{
    auto* Node = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), false);
    G.Lit(Node, TEXT("InString"), Name);
    return G.Out(Node);
}

UEdGraphPin* DynamicName(FBlahajGraph& G, UEdGraphPin* Key, const FString& Suffix)
{
    auto* Concat = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), false);
    G.Link(Key, G.In(Concat, TEXT("A")));
    G.Lit(Concat, TEXT("B"), Suffix);
    auto* Name = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), false);
    G.Link(G.Out(Concat), G.In(Name, TEXT("InString")));
    return G.Out(Name);
}

UEdGraphPin* GetScalar(FBlahajGraph& G, UMaterialParameterCollection* MPC, UEdGraphPin* Name)
{
    auto* Node = G.Call(UKismetMaterialLibrary::StaticClass(), TEXT("GetScalarParameterValue"));
    G.LitObj(Node, TEXT("Collection"), MPC);
    G.Link(Name, G.In(Node, TEXT("ParameterName")));
    return G.Out(Node);
}

UEdGraphPin* GetVector(FBlahajGraph& G, UMaterialParameterCollection* MPC, UEdGraphPin* Name)
{
    auto* Node = G.Call(UKismetMaterialLibrary::StaticClass(), TEXT("GetVectorParameterValue"));
    G.LitObj(Node, TEXT("Collection"), MPC);
    G.Link(Name, G.In(Node, TEXT("ParameterName")));
    return G.Out(Node);
}

UK2Node_CallFunction* SetScalar(FBlahajGraph& G, UMaterialParameterCollection* MPC, UEdGraphPin* Name,
    UEdGraphPin* Value, const FString& Literal = FString())
{
    auto* Node = G.Call(UKismetMaterialLibrary::StaticClass(), TEXT("SetScalarParameterValue"));
    G.LitObj(Node, TEXT("Collection"), MPC);
    G.Link(Name, G.In(Node, TEXT("ParameterName")));
    if (Value)
        G.Link(Value, G.In(Node, TEXT("ParameterValue")));
    else
        G.Lit(Node, TEXT("ParameterValue"), Literal);
    return Node;
}

UK2Node_CallFunction* SetVector(FBlahajGraph& G, UMaterialParameterCollection* MPC, UEdGraphPin* Name,
    UEdGraphPin* Value, const FLinearColor& Literal = FLinearColor::White)
{
    auto* Node = G.Call(UKismetMaterialLibrary::StaticClass(), TEXT("SetVectorParameterValue"));
    G.LitObj(Node, TEXT("Collection"), MPC);
    G.Link(Name, G.In(Node, TEXT("ParameterName")));
    if (!Value)
    {
        // The color is passed by reference, so a literal must come from a Make Color node.
        auto* Make = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeColor"), false);
        G.Lit(Make, TEXT("R"), FString::SanitizeFloat(Literal.R));
        G.Lit(Make, TEXT("G"), FString::SanitizeFloat(Literal.G));
        G.Lit(Make, TEXT("B"), FString::SanitizeFloat(Literal.B));
        G.Lit(Make, TEXT("A"), FString::SanitizeFloat(Literal.A));
        Value = G.Out(Make);
    }
    G.Link(Value, G.In(Node, TEXT("ParameterValue")));
    return Node;
}

FName SwatchTintVar(int32 Index) { return FName(*FString::Printf(TEXT("SwatchTint_%d"), Index)); }
FName SwatchNameVar(int32 Index) { return FName(*FString::Printf(TEXT("SwatchName_%d"), Index)); }

// Snapshot the live MPC values (and, from the Customizer, the swatch palette) into a new save.
void EmitSave(FBlahajGraph& G, UClass* SaveClass, UMaterialParameterCollection* MPC, const TArray<FString>& Keys,
    int32 PaletteSize = 0, bool bFromCustomizer = false)
{
    auto* Create = G.Call(UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"));
    G.LitObj(Create, TEXT("SaveGameClass"), SaveClass);
    auto* AsSave = G.Cast(SaveClass, G.Out(Create));
    UEdGraphPin* Save = AsSave->GetCastResultPin();
    for (const FString& Key : Keys)
    {
        G.SetOn(SaveClass, FName(Key + TEXT("Finish")), Save, GetScalar(G, MPC, LiteralName(G, Key + TEXT("Finish"))));
        G.SetOn(SaveClass, FName(Key + TEXT("Color")), Save, GetVector(G, MPC, LiteralName(G, Key + TEXT("Color"))));
        G.SetOn(SaveClass, FName(Key + TEXT("Eyes")), Save, GetScalar(G, MPC, LiteralName(G, Key + TEXT("Eyes"))));
    }
    if (bFromCustomizer)
    {
        // Eyes are per bag now; the old global toggle is retired once the Customizer saves.
        G.SetOnLit(SaveClass, TEXT("HeartEyes"), Save, TEXT("0.0"));
        G.SetOn(SaveClass, TEXT("AccentColor"), Save, G.Get(TEXT("Accent")));
        G.SetOn(SaveClass, TEXT("UIScale"), Save, G.Get(TEXT("UIScale")));
        G.SetOn(SaveClass, TEXT("SizePreset"), Save, G.Get(TEXT("SizePreset")));
        G.SetOnLit(SaveClass, TEXT("bAppearanceSaved"), Save, TEXT("true"));
    }
    else
    {
        G.SetOn(SaveClass, TEXT("HeartEyes"), Save, GetScalar(G, MPC, LiteralName(G, TEXT("HeartEyes"))));
    }
    for (int32 Index = 0; Index < PaletteSize; ++Index)
    {
        G.SetOn(SaveClass, SwatchTintVar(Index), Save, G.Get(SwatchTintVar(Index)));
        G.SetOn(SaveClass, SwatchNameVar(Index), Save, G.Get(SwatchNameVar(Index)));
    }
    if (PaletteSize > 0)
    {
        G.SetOn(SaveClass, TEXT("bPaletteCustom"), Save, G.Get(TEXT("bPaletteCustom")));
    }
    auto* Write = G.Call(UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"));
    G.Link(Save, G.In(Write, TEXT("SaveGameObject")));
    G.Lit(Write, TEXT("SlotName"), SlotName);
    G.Lit(Write, TEXT("UserIndex"), TEXT("0"));
}

// --- Widget construction helpers -----------------------------------------------------------

struct FWidgetMaker
{
    UWidgetBlueprint* Blueprint;
    UWidgetTree* Tree;

    template <typename T>
    T* Make(const FString& Name, bool bVariable = false)
    {
        T* Widget = Tree->ConstructWidget<T>(T::StaticClass(), FName(*Name));
        Widget->bIsVariable = bVariable;
        return Widget;
    }

    UTextBlock* Text(const FString& Name, const FString& Value, int32 Size, const FLinearColor& Color,
        bool bBold = false, bool bVariable = false)
    {
        UTextBlock* Block = Make<UTextBlock>(Name, bVariable);
        Block->SetText(FText::FromString(Value));
        FSlateFontInfo Font = Block->GetFont();
        Font.Size = Size;
        Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
        Font.LetterSpacing = bBold ? 60 : 0;
        Block->SetFont(Font);
        Block->SetColorAndOpacity(FSlateColor(Color));
        return Block;
    }

    static FButtonStyle Style()
    {
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.80f, 0.80f, 0.80f, 1.0f), 8.0f));
        Style.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.25f, 1.25f, 1.25f, 1.0f), 8.0f));
        Style.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.60f, 0.60f, 0.60f, 1.0f), 8.0f));
        Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.40f, 0.40f, 0.40f, 1.0f), 8.0f));
        Style.SetNormalPadding(FMargin(0));
        Style.SetPressedPadding(FMargin(0));
        return Style;
    }

    UButton* Button(const FString& Name, const FLinearColor& Background)
    {
        UButton* Result = Make<UButton>(Name, true);
        Result->SetStyle(Style());
        Result->SetBackgroundColor(Background);
        return Result;
    }

    UButton* TextButton(const FString& Name, const FString& Label, const FLinearColor& Background,
        int32 Size = 15, UTextBlock** OutText = nullptr, bool bTextVariable = false)
    {
        UButton* Result = Button(Name, Background);
        UTextBlock* Caption = Text(Name + TEXT("Text"), Label, Size, TextColor, true, bTextVariable);
        Caption->SetJustification(ETextJustify::Center);
        if (UButtonSlot* Slot = Cast<UButtonSlot>(Result->AddChild(Caption)))
        {
            Slot->SetPadding(FMargin(18, 10));
            Slot->SetHorizontalAlignment(HAlign_Center);
            Slot->SetVerticalAlignment(VAlign_Center);
        }
        if (OutText)
        {
            *OutText = Caption;
        }
        return Result;
    }

    UBorder* Card(const FString& Name, const FLinearColor& Color, float Radius, const FMargin& Padding, bool bVariable = false)
    {
        UBorder* Result = Make<UBorder>(Name, bVariable);
        Result->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Radius));
        Result->SetBrushColor(Color);
        Result->SetPadding(Padding);
        return Result;
    }

    USizeBox* Sized(const FString& Name, UWidget* Child, float Width, float Height)
    {
        USizeBox* Box = Make<USizeBox>(Name);
        if (Width > 0) Box->SetWidthOverride(Width);
        if (Height > 0) Box->SetHeightOverride(Height);
        Box->AddChild(Child);
        return Box;
    }

    USpacer* Gap(const FString& Name, float W, float H)
    {
        USpacer* Result = Make<USpacer>(Name);
        Result->SetSize(FVector2D(W, H));
        return Result;
    }

    UEditableTextBox* TextBox(const FString& Name, const FString& Hint)
    {
        UEditableTextBox* Box = Make<UEditableTextBox>(Name, true);
        Box->SetHintText(FText::FromString(Hint));
        FEditableTextBoxStyle& Style = Box->WidgetStyle;
        const FLinearColor Edge(0.050f, 0.062f, 0.095f, 1.0f);
        Style.SetBackgroundImageNormal(FSlateRoundedBoxBrush(InsetColor, 8.0f, Edge, 1.0f));
        Style.SetBackgroundImageHovered(FSlateRoundedBoxBrush(InsetColor, 8.0f, FLinearColor(0.09f, 0.11f, 0.16f, 1.0f), 1.0f));
        Style.SetBackgroundImageFocused(FSlateRoundedBoxBrush(InsetColor, 8.0f, AccentColor, 1.5f));
        Style.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(InsetColor, 8.0f, Edge, 1.0f));
        Style.SetBackgroundColor(FSlateColor(FLinearColor::White));
        Style.SetForegroundColor(FSlateColor(TextColor));
        Style.SetFocusedForegroundColor(FSlateColor(TextColor));
        Style.SetPadding(FMargin(14, 9));
        FSlateFontInfo Font = Style.TextStyle.Font;
        Font.Size = 14;
        Font.TypefaceFontName = FName(TEXT("Regular"));
        Style.SetFont(Font);
        Box->SetSelectAllTextWhenFocused(true);
        Box->SetClearKeyboardFocusOnCommit(true);
        return Box;
    }

    // Section caption with an optional muted hint.
    UHorizontalBox* Section(const FString& Name, const FString& Caption, const FString& Hint = FString())
    {
        UHorizontalBox* Row = Make<UHorizontalBox>(Name);
        UHorizontalBoxSlot* CaptionSlot = Row->AddChildToHorizontalBox(Text(Name + TEXT("Caption"), Caption, 13, TextColor, true));
        CaptionSlot->SetVerticalAlignment(VAlign_Center);
        if (!Hint.IsEmpty())
        {
            UHorizontalBoxSlot* HintSlot = Row->AddChildToHorizontalBox(Text(Name + TEXT("Hint"), Hint, 12, MutedText));
            HintSlot->SetPadding(FMargin(14, 0, 0, 0));
            HintSlot->SetVerticalAlignment(VAlign_Center);
        }
        return Row;
    }

    UImage* Icon(const FString& Name, UTexture2D* Texture, float Size, bool bVariable = false)
    {
        UImage* Result = Make<UImage>(Name, bVariable);
        Result->SetBrushFromTexture(Texture, false);
        Result->SetDesiredSizeOverride(FVector2D(Size, Size));
        return Result;
    }

    // Button holding a centered icon.
    UButton* IconButton(const FString& Name, const FLinearColor& Background, UTexture2D* Texture, float IconSize)
    {
        UButton* Result = Button(Name, Background);
        USizeBox* Box = Sized(Name + TEXT("IconSize"), Icon(Name + TEXT("Icon"), Texture, IconSize), IconSize, IconSize);
        if (UButtonSlot* Slot = Cast<UButtonSlot>(Result->AddChild(Box)))
        {
            Slot->SetPadding(FMargin(0));
            Slot->SetHorizontalAlignment(HAlign_Center);
            Slot->SetVerticalAlignment(VAlign_Center);
        }
        return Result;
    }

    // Button with an optional leading icon and a caption.
    UButton* IconTextButton(const FString& Name, const FString& Label, UTexture2D* Texture)
    {
        UButton* Result = Button(Name, ButtonColor);
        UHorizontalBox* Row = Make<UHorizontalBox>(Name + TEXT("Row"));
        if (Texture)
        {
            UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(
                Sized(Name + TEXT("IconSize"), Icon(Name + TEXT("Icon"), Texture, 18), 18, 18));
            IconSlot->SetPadding(FMargin(0, 0, 8, 0));
            IconSlot->SetVerticalAlignment(VAlign_Center);
        }
        UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text(Name + TEXT("Text"), Label, 13, TextColor, true));
        TextSlot->SetVerticalAlignment(VAlign_Center);
        if (UButtonSlot* Slot = Cast<UButtonSlot>(Result->AddChild(Row)))
        {
            Slot->SetPadding(FMargin(12, 8));
            Slot->SetHorizontalAlignment(HAlign_Center);
            Slot->SetVerticalAlignment(VAlign_Center);
        }
        return Result;
    }

    UBorder* Divider(const FString& Name)
    {
        UBorder* Line = Make<UBorder>(Name);
        Line->SetBrushColor(DividerColor);
        Line->SetPadding(FMargin(0));
        return Line;
    }
};

UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Padding = FMargin(0), bool bFill = false,
    EHorizontalAlignment H = HAlign_Fill)
{
    UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child);
    Slot->SetPadding(Padding);
    Slot->SetHorizontalAlignment(H);
    Slot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
    return Slot;
}

UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& Padding = FMargin(0), bool bFill = false,
    EVerticalAlignment V = VAlign_Center)
{
    UHorizontalBoxSlot* Slot = Box->AddChildToHorizontalBox(Child);
    Slot->SetPadding(Padding);
    Slot->SetVerticalAlignment(V);
    Slot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
    return Slot;
}

UK2Node_ComponentBoundEvent* BoundEvent(FBlahajGraph& G, UWidgetBlueprint* Blueprint, FName Widget,
    UClass* WidgetClass, FName Delegate)
{
    UClass* Skeleton = Blueprint->SkeletonGeneratedClass ? Blueprint->SkeletonGeneratedClass : Blueprint->GeneratedClass;
    FObjectProperty* Property = FindFProperty<FObjectProperty>(Skeleton, Widget);
    FMulticastDelegateProperty* DelegateProperty = FindFProperty<FMulticastDelegateProperty>(WidgetClass, Delegate);
    if (!Property || !DelegateProperty)
    {
        G.Fail(FString::Printf(TEXT("Cannot bind %s.%s"), *Widget.ToString(), *Delegate.ToString()));
        return nullptr;
    }
    auto* Node = NewObject<UK2Node_ComponentBoundEvent>(G.Graph);
    Node->InitializeComponentBoundEventParams(Property, DelegateProperty);
    G.Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->PostPlacedNewNode();
    Node->AllocateDefaultPins();
    Node->NodePosX = G.X;
    Node->NodePosY = G.Y;
    return Node;
}

UEdGraphPin* WidgetRef(FBlahajGraph& G, const FString& Name)
{
    return G.Get(FName(*Name));
}

void SetButtonColor(FBlahajGraph& G, const FString& Button, UEdGraphPin* bSelected,
    const FLinearColor& On, const FLinearColor& Off)
{
    auto* Select = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), false);
    G.Lit(Select, TEXT("A"), FBlahajGraph::Color(On));
    G.Lit(Select, TEXT("B"), FBlahajGraph::Color(Off));
    G.Link(bSelected, G.In(Select, TEXT("bPickA")));
    auto* Set = G.Call(UButton::StaticClass(), TEXT("SetBackgroundColor"));
    G.Link(WidgetRef(G, Button), G.In(Set, UEdGraphSchema_K2::PN_Self));
    G.Link(G.Out(Select), G.In(Set, TEXT("InBackgroundColor")));
}

void SetLabel(FBlahajGraph& G, const FString& Widget, const FString& Value)
{
    auto* Set = G.Call(UTextBlock::StaticClass(), TEXT("SetText"));
    G.Link(WidgetRef(G, Widget), G.In(Set, UEdGraphSchema_K2::PN_Self));
    G.LitText(Set, TEXT("InText"), Value);
}

UEdGraphPin* IntLiteral(FBlahajGraph& G, UEdGraphPin* A, int32 B, FName Op)
{
    auto* Node = G.Call(UKismetMathLibrary::StaticClass(), Op, false);
    G.Link(A, G.In(Node, TEXT("A")));
    G.Lit(Node, TEXT("B"), FString::FromInt(B));
    return G.Out(Node);
}
}

// =====================================================================================
// Save class
// =====================================================================================

UClass* UBlahajAuthoringLibrary::CreateCustomizerSave(const TArray<FString>& Keys, int32 NumSwatches, FString& Error)
{
    if (Exists(SaveClassPath))
    {
        Error = TEXT("BP_BlahajSave already exists.");
        return nullptr;
    }
    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(USaveGame::StaticClass(),
        CreatePackage(SaveClassPath), TEXT("BP_BlahajSave"), BPTYPE_Normal);
    for (const FString& Key : Keys)
    {
        AddVariable(Blueprint, FName(Key + TEXT("Finish")), RealPin());
        AddVariable(Blueprint, FName(Key + TEXT("Color")), ColorPin());
    }
    AddVariable(Blueprint, TEXT("HeartEyes"), RealPin());   // pre-1.4 global toggle, migrated on load
    for (const FString& Key : Keys)
    {
        AddVariable(Blueprint, FName(Key + TEXT("Eyes")), RealPin());
    }
    // Customizer appearance.
    AddVariable(Blueprint, TEXT("bAppearanceSaved"), BoolPin());
    AddVariable(Blueprint, TEXT("AccentColor"), ColorPin());
    AddVariable(Blueprint, TEXT("UIScale"), RealPin());
    AddVariable(Blueprint, TEXT("SizePreset"), IntPin());
    // Swatch palette: only applied when the player has customized it.
    AddVariable(Blueprint, TEXT("bPaletteCustom"), BoolPin());
    for (int32 Index = 0; Index < NumSwatches; ++Index)
    {
        AddVariable(Blueprint, SwatchTintVar(Index), ColorPin());
        AddVariable(Blueprint, SwatchNameVar(Index), StringPin());
    }
    TArray<FString> Errors;
    if (!Compile(Blueprint, Errors, TEXT("save")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return Blueprint->GeneratedClass;
}

// =====================================================================================
// Preview stage
// =====================================================================================

UClass* UBlahajAuthoringLibrary::CreatePreviewStage(UStaticMesh* Mesh, UTextureRenderTarget2D* Target, FString& Error)
{
    if (!Mesh || !Target)
    {
        Error = TEXT("Missing preview mesh or render target.");
        return nullptr;
    }
    if (Exists(StagePath))
    {
        Error = TEXT("BP_BlahajPreviewStage already exists.");
        return nullptr;
    }
    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(),
        CreatePackage(StagePath), TEXT("BP_BlahajPreviewStage"), BPTYPE_Normal);
    USimpleConstructionScript* SCS = Blueprint->SimpleConstructionScript;

    USCS_Node* Root = SCS->CreateNode(USceneComponent::StaticClass(), TEXT("StageRoot"));
    SCS->AddNode(Root);
    USCS_Node* Turntable = SCS->CreateNode(USceneComponent::StaticClass(), TEXT("Turntable"));
    Root->AddChildNode(Turntable);

    // Center the shark on the turntable and find its long axis.
    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    const FVector Extent = Bounds.BoxExtent;
    const bool bLongX = Extent.X >= Extent.Y;
    const double Length = FMath::Max3(Extent.X, Extent.Y, Extent.Z) * 2.0;

    USCS_Node* Shark = SCS->CreateNode(UStaticMeshComponent::StaticClass(), TEXT("Shark"));
    Turntable->AddChildNode(Shark);
    auto* SharkTemplate = CastChecked<UStaticMeshComponent>(Shark->ComponentTemplate);
    SharkTemplate->SetStaticMesh(Mesh);
    SharkTemplate->SetRelativeLocation(-Bounds.Origin);
    SharkTemplate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SharkTemplate->SetCastShadow(false);

    // Camera looks at the side of the shark, slightly from above.
    const double Fov = 32.0;
    const double Distance = (Length * 0.62) / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5));
    const FVector Side = bLongX ? FVector(0, -1, 0) : FVector(1, 0, 0);
    const FVector CameraPos = Side * Distance + FVector(0, 0, Distance * 0.30);
    USCS_Node* Capture = SCS->CreateNode(USceneCaptureComponent2D::StaticClass(), TEXT("Capture"));
    Root->AddChildNode(Capture);
    auto* CaptureTemplate = CastChecked<USceneCaptureComponent2D>(Capture->ComponentTemplate);
    CaptureTemplate->SetRelativeLocation(CameraPos);
    CaptureTemplate->SetRelativeRotation((-CameraPos).Rotation());
    CaptureTemplate->FOVAngle = Fov;
    CaptureTemplate->TextureTarget = Target;
    CaptureTemplate->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    CaptureTemplate->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    CaptureTemplate->bCaptureEveryFrame = true;
    CaptureTemplate->bCaptureOnMovement = false;
    CaptureTemplate->bAlwaysPersistRenderingState = true;
    // The capture blends in every unbound post-process volume of the level, so heists could
    // darken or grade the preview. Pin exposure, grading and local exposure to neutral values.
    FPostProcessSettings& Post = CaptureTemplate->PostProcessSettings;
    CaptureTemplate->PostProcessBlendWeight = 1.0f;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 0.0f;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
    Post.bOverride_LocalExposureHighlightContrastScale = true;
    Post.LocalExposureHighlightContrastScale = 1.0f;
    Post.bOverride_LocalExposureShadowContrastScale = true;
    Post.LocalExposureShadowContrastScale = 1.0f;
    Post.bOverride_LocalExposureDetailStrength = true;
    Post.LocalExposureDetailStrength = 1.0f;
    const FVector4 One(1.0, 1.0, 1.0, 1.0);
    const FVector4 Zero(0.0, 0.0, 0.0, 0.0);
    Post.bOverride_ColorSaturation = true;   Post.ColorSaturation = One;
    Post.bOverride_ColorContrast = true;     Post.ColorContrast = One;
    Post.bOverride_ColorGamma = true;        Post.ColorGamma = One;
    Post.bOverride_ColorGain = true;         Post.ColorGain = One;
    Post.bOverride_ColorOffset = true;       Post.ColorOffset = Zero;
    Post.bOverride_ColorSaturationShadows = true;    Post.ColorSaturationShadows = One;
    Post.bOverride_ColorContrastShadows = true;      Post.ColorContrastShadows = One;
    Post.bOverride_ColorGammaShadows = true;         Post.ColorGammaShadows = One;
    Post.bOverride_ColorGainShadows = true;          Post.ColorGainShadows = One;
    Post.bOverride_ColorOffsetShadows = true;        Post.ColorOffsetShadows = Zero;
    Post.bOverride_ColorSaturationMidtones = true;   Post.ColorSaturationMidtones = One;
    Post.bOverride_ColorContrastMidtones = true;     Post.ColorContrastMidtones = One;
    Post.bOverride_ColorGammaMidtones = true;        Post.ColorGammaMidtones = One;
    Post.bOverride_ColorGainMidtones = true;         Post.ColorGainMidtones = One;
    Post.bOverride_ColorOffsetMidtones = true;       Post.ColorOffsetMidtones = Zero;
    Post.bOverride_ColorSaturationHighlights = true; Post.ColorSaturationHighlights = One;
    Post.bOverride_ColorContrastHighlights = true;   Post.ColorContrastHighlights = One;
    Post.bOverride_ColorGammaHighlights = true;      Post.ColorGammaHighlights = One;
    Post.bOverride_ColorGainHighlights = true;       Post.ColorGainHighlights = One;
    Post.bOverride_ColorOffsetHighlights = true;     Post.ColorOffsetHighlights = Zero;
    Post.bOverride_WhiteTemp = true;                 Post.WhiteTemp = 6500.0f;
    Post.bOverride_SceneColorTint = true;            Post.SceneColorTint = FLinearColor::White;
    Post.bOverride_ColorGradingIntensity = true;     Post.ColorGradingIntensity = 0.0f;
    Post.bOverride_ToneCurveAmount = true;           Post.ToneCurveAmount = 1.0f;
    Post.bOverride_FilmGrainIntensity = true;        Post.FilmGrainIntensity = 0.0f;
    Post.bOverride_AmbientOcclusionIntensity = true; Post.AmbientOcclusionIntensity = 0.0f;
    Post.bOverride_SceneFringeIntensity = true;      Post.SceneFringeIntensity = 0.0f;
    Post.bOverride_BloomIntensity = true;
    Post.BloomIntensity = 0.0f;
    Post.bOverride_VignetteIntensity = true;
    Post.VignetteIntensity = 0.0f;
    for (const TCHAR* Flag : { TEXT("Fog"), TEXT("VolumetricFog"), TEXT("Atmosphere"), TEXT("MotionBlur"),
        TEXT("EyeAdaptation"), TEXT("LocalExposure"), TEXT("AmbientOcclusion"), TEXT("DistanceFieldAO"),
        TEXT("ScreenSpaceAO"), TEXT("ContactShadows"), TEXT("CapsuleShadows"), TEXT("Grain"), TEXT("Vignette"),
        TEXT("Bloom"), TEXT("LensFlares") })
    {
        FEngineShowFlagsSetting Setting;
        Setting.ShowFlagName = Flag;
        Setting.Enabled = false;
        CaptureTemplate->ShowFlagSettings.Add(Setting);
    }

    // Bright studio lighting, far away from any level light: key, fill, rim and a soft under-light
    // so the belly and the far side never fall to black.
    struct FLightSpec { const TCHAR* Name; FVector Direction; float Candela; FLinearColor Color; };
    const FLightSpec Lights[] = {
        { TEXT("KeyLight"), FVector(-0.45, -0.75, 0.55), 42.0f, FLinearColor(1.0f, 0.97f, 0.93f) },
        { TEXT("FillLight"), FVector(0.70, -0.55, 0.20), 22.0f, FLinearColor(0.88f, 0.93f, 1.0f) },
        { TEXT("RimLight"), FVector(0.20, 0.90, 0.45), 26.0f, FLinearColor(0.92f, 0.95f, 1.0f) },
        { TEXT("UnderLight"), FVector(-0.10, -0.60, -0.80), 12.0f, FLinearColor(0.95f, 0.95f, 1.0f) },
        { TEXT("BackFill"), FVector(-0.60, 0.70, 0.10), 14.0f, FLinearColor(0.95f, 0.92f, 1.0f) },
    };
    for (const FLightSpec& Spec : Lights)
    {
        USCS_Node* Light = SCS->CreateNode(UPointLightComponent::StaticClass(), Spec.Name);
        Root->AddChildNode(Light);
        auto* LightTemplate = CastChecked<UPointLightComponent>(Light->ComponentTemplate);
        FVector Dir = bLongX ? Spec.Direction : FVector(-Spec.Direction.Y, Spec.Direction.X, Spec.Direction.Z);
        LightTemplate->SetRelativeLocation(Dir.GetSafeNormal() * Distance * 0.9);
        LightTemplate->IntensityUnits = ELightUnits::Candelas;
        LightTemplate->Intensity = Spec.Candela;
        LightTemplate->LightColor = Spec.Color.ToFColor(true);
        LightTemplate->AttenuationRadius = Distance * 4.0f;
        LightTemplate->CastShadows = false;
        LightTemplate->bUseInverseSquaredFalloff = true;
        LightTemplate->SpecularScale = 0.6f;
    }

    TArray<FString> Errors;
    if (!Compile(Blueprint, Errors, TEXT("components")))
    {
        Error = Joined(Errors);
        return nullptr;
    }

    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    FBlahajGraph G(Blueprint, Graph, Errors);

    // SetPreviewMaterial(Material)
    auto* SetMat = G.Custom(TEXT("SetPreviewMaterial"), { { TEXT("Material"), ObjectPin(UMaterialInterface::StaticClass()) } });
    G.Begin(SetMat, 0, 0);
    auto* Apply = G.Call(UPrimitiveComponent::StaticClass(), TEXT("SetMaterial"));
    G.Link(G.Get(TEXT("Shark")), G.In(Apply, UEdGraphSchema_K2::PN_Self));
    G.Lit(Apply, TEXT("ElementIndex"), TEXT("0"));
    G.Link(G.Out(SetMat, TEXT("Material")), G.In(Apply, TEXT("Material")));

    // BeginPlay: render only the shark.
    auto* Begin = G.Override(AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    G.Begin(Begin, 0, 400);
    auto* ShowOnly = G.Call(USceneCaptureComponent::StaticClass(), TEXT("ShowOnlyComponent"));
    G.Link(G.Get(TEXT("Capture")), G.In(ShowOnly, UEdGraphSchema_K2::PN_Self));
    G.Link(G.Get(TEXT("Shark")), G.In(ShowOnly, TEXT("InComponent")));

    // Tick: slow turntable spin (also while paused).
    auto* Tick = G.Override(AActor::StaticClass(), TEXT("ReceiveTick"));
    G.Begin(Tick, 0, 800);
    auto* Speed = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Multiply_DoubleDouble"), false);
    G.Link(G.Out(Tick, TEXT("DeltaSeconds")), G.In(Speed, TEXT("A")));
    G.Lit(Speed, TEXT("B"), TEXT("28.0"));
    auto* Rot = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeRotator"), false);
    G.Link(G.Out(Speed), G.In(Rot, TEXT("Yaw")));
    auto* Spin = G.Call(USceneComponent::StaticClass(), TEXT("K2_AddLocalRotation"));
    G.Link(G.Get(TEXT("Turntable")), G.In(Spin, UEdGraphSchema_K2::PN_Self));
    G.Link(G.Out(Rot), G.In(Spin, TEXT("DeltaRotation")));

    if (!Errors.IsEmpty() || !Compile(Blueprint, Errors, TEXT("graph")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    AActor* Defaults = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
    Defaults->PrimaryActorTick.bCanEverTick = true;
    Defaults->PrimaryActorTick.bStartWithTickEnabled = true;
    Defaults->PrimaryActorTick.bTickEvenWhenPaused = true;
    Defaults->SetActorEnableCollision(false);
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return Blueprint->GeneratedClass;
}

// =====================================================================================
// Customizer widget
// =====================================================================================

UClass* UBlahajAuthoringLibrary::CreateCustomizerWidget(UClass* SaveClass, UClass* StageClass,
    UMaterialParameterCollection* MPC, UTextureRenderTarget2D* Target,
    const TArray<UTexture2D*>& Thumbnails, const TArray<UTexture2D*>& Chips, const TArray<UTexture2D*>& Icons,
    const TArray<FString>& FinishNames,
    const TArray<FString>& Keys, const TArray<FString>& Labels, const TArray<FLinearColor>& Defaults,
    const TArray<UMaterialInterface*>& Materials, const TArray<FLinearColor>& SwatchTints,
    const TArray<FLinearColor>& SwatchDisplay, const TArray<FString>& SwatchNames, FString& Error)
{
    const int32 NumBags = Keys.Num();
    const int32 NumFinishes = FinishNames.Num();
    const int32 NumSwatches = SwatchTints.Num();
    if (!SaveClass || !StageClass || !MPC || !Target || NumBags == 0 || Labels.Num() != NumBags ||
        Defaults.Num() != NumBags || Materials.Num() != NumBags || Thumbnails.Num() != NumFinishes ||
        Chips.Num() != NumFinishes || Icons.Num() != 4 ||
        SwatchDisplay.Num() != NumSwatches || SwatchNames.Num() != NumSwatches)
    {
        Error = TEXT("Customizer inputs are incomplete.");
        return nullptr;
    }
    if (Exists(WidgetPath))
    {
        Error = TEXT("WBP_BlahajCustomizer already exists.");
        return nullptr;
    }
    UTexture2D* CheckIcon = Icons[0];
    UTexture2D* GearIcon = Icons[1];
    UTexture2D* HeartIcon = Icons[2];
    UTexture2D* StarIcon = Icons[3];

    // Accent presets (sRGB hex), size presets and eye styles.
    const TCHAR* AccentHex[] = { TEXT("3C8DDB"), TEXT("1FA79B"), TEXT("3FB872"), TEXT("E8A33D"),
        TEXT("F0643C"), TEXT("E2445C"), TEXT("E65AA8"), TEXT("8B5CF6") };
    const TCHAR* AccentNames[] = { TEXT("Blahaj Blue"), TEXT("Teal"), TEXT("Green"), TEXT("Amber"),
        TEXT("Orange"), TEXT("Red"), TEXT("Pink"), TEXT("Purple") };
    const int32 NumAccents = UE_ARRAY_COUNT(AccentHex);
    auto AccentLinear = [&](int32 Index) { return FLinearColor::FromSRGBColor(FColor::FromHex(AccentHex[Index])); };
    const FLinearColor DefaultAccent = AccentLinear(0);
    const TCHAR* SizeNames[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Custom") };
    const float SizeScales[] = { 0.70f, 0.85f, 1.0f };
    const TCHAR* EyeNames[] = { TEXT("None"), TEXT("Heart"), TEXT("Starry") };
    UTexture2D* EyeIcons[] = { nullptr, HeartIcon, StarIcon };

    auto* Blueprint = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(UUserWidget::StaticClass(),
        CreatePackage(WidgetPath), TEXT("WBP_BlahajCustomizer"), BPTYPE_Normal,
        UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!Blueprint || !Blueprint->WidgetTree)
    {
        Error = TEXT("Could not create the widget Blueprint.");
        return nullptr;
    }
    FWidgetMaker W{ Blueprint, Blueprint->WidgetTree };

    // ---------------- Layout ----------------
    // Virtual canvas is 1920x1080. "Large" is this layout at 100%; the other sizes scale the whole panel.
    UCanvasPanel* Root = W.Make<UCanvasPanel>(TEXT("Root"));
    W.Tree->RootWidget = Root;

    UBorder* Dim = W.Make<UBorder>(TEXT("Dim"));
    Dim->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.004f, 0.70f));
    Dim->SetVisibility(ESlateVisibility::Visible);   // swallow clicks behind the panel
    UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dim);
    DimSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    DimSlot->SetOffsets(FMargin(0));

    UBorder* Frame = W.Card(TEXT("Frame"), FLinearColor(0.045f, 0.060f, 0.100f, 1.0f), 18.0f, FMargin(1), true);
    Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
    UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Frame);
    PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
    PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
    PanelSlot->SetSize(FVector2D(1680, 920));
    PanelSlot->SetPosition(FVector2D(0, 0));
    UBorder* Panel = W.Card(TEXT("Panel"), PanelColor, 17.0f, FMargin(0));
    Frame->SetContent(Panel);
    UOverlay* PanelStack = W.Make<UOverlay>(TEXT("PanelStack"));
    Panel->SetContent(PanelStack);

    UVerticalBox* Shell = W.Make<UVerticalBox>(TEXT("Shell"));
    UOverlaySlot* ShellSlot = PanelStack->AddChildToOverlay(Shell);
    ShellSlot->SetHorizontalAlignment(HAlign_Fill);
    ShellSlot->SetVerticalAlignment(VAlign_Fill);

    UBorder* TopStrip = W.Card(TEXT("AccentStrip"), DefaultAccent, 2.0f, FMargin(0), true);
    AddV(Shell, W.Sized(TEXT("AccentStripSize"), TopStrip, 0, 3), FMargin(32, 0, 32, 0));

    UVerticalBox* Main = W.Make<UVerticalBox>(TEXT("Main"));
    AddV(Shell, Main, FMargin(32, 22, 32, 24), true);

    // Header
    UHorizontalBox* Header = W.Make<UHorizontalBox>(TEXT("Header"));
    AddV(Main, Header);
    UVerticalBox* TitleBox = W.Make<UVerticalBox>(TEXT("TitleBox"));
    AddH(Header, TitleBox, FMargin(0), true);
    UHorizontalBox* TitleRow = W.Make<UHorizontalBox>(TEXT("TitleRow"));
    AddV(TitleBox, TitleRow);
    AddH(TitleRow, W.Text(TEXT("TitleA"), TEXT("BLAHAJ"), 30, TextColor, true));
    // The border's content color tints the white word with the accent.
    UBorder* TitleTint = W.Card(TEXT("TitleTint"), FLinearColor(0, 0, 0, 0), 0.0f, FMargin(0), true);
    TitleTint->SetContent(W.Text(TEXT("TitleB"), TEXT("CUSTOMIZER"), 30, FLinearColor::White, true));
    TitleTint->SetContentColorAndOpacity(FMath::Lerp(DefaultAccent, FLinearColor::White, 0.35f));
    AddH(TitleRow, TitleTint, FMargin(12, 0, 0, 0));
    AddV(TitleBox, W.Text(TEXT("Subtitle"),
        TEXT("Style every loot bag. Changes apply instantly and are saved automatically."), 14, MutedText),
        FMargin(0, 4, 0, 0));
    AddH(Header, W.Sized(TEXT("SettingsButtonSize"), W.IconButton(TEXT("SettingsButton"), ButtonColor, GearIcon, 24), 46, 46),
        FMargin(16, 0, 0, 0), false, VAlign_Top);
    AddH(Header, W.Sized(TEXT("CloseButtonSize"), W.TextButton(TEXT("CloseButton"), TEXT("CLOSE"), ButtonColor, 14), 0, 46),
        FMargin(10, 0, 0, 0), false, VAlign_Top);

    AddV(Main, W.Gap(TEXT("HeaderGap"), 1, 22));

    UHorizontalBox* Body = W.Make<UHorizontalBox>(TEXT("Body"));
    AddV(Main, Body, FMargin(0), true);

    // ---- Left: bag types ----
    UBorder* BagCard = W.Card(TEXT("BagCard"), CardColor, 14.0f, FMargin(14, 14));
    AddH(Body, W.Sized(TEXT("BagCardSize"), BagCard, 250, 0), FMargin(0), false, VAlign_Fill);
    UVerticalBox* BagList = W.Make<UVerticalBox>(TEXT("BagList"));
    BagCard->SetContent(BagList);
    for (int32 Index = 0; Index < NumBags; ++Index)
    {
        UButton* Bag = W.Button(FString::Printf(TEXT("Bag_%d"), Index), ButtonColor);
        UHorizontalBox* Row = W.Make<UHorizontalBox>(FString::Printf(TEXT("BagRow_%d"), Index));
        // The chip shows the bag's plush color, or its pattern when a finish is chosen.
        UImage* Chip = W.Icon(FString::Printf(TEXT("BagChip_%d"), Index), Chips[0], 18, true);
        Chip->SetColorAndOpacity(FLinearColor(Defaults[Index].R * 0.5f, Defaults[Index].G * 0.5f, Defaults[Index].B * 0.5f, 1.0f));
        AddH(Row, W.Sized(FString::Printf(TEXT("BagChipSize_%d"), Index), Chip, 18, 18), FMargin(0, 0, 12, 0));
        UVerticalBox* Names = W.Make<UVerticalBox>(FString::Printf(TEXT("BagNames_%d"), Index));
        AddH(Row, Names, FMargin(0), true);
        AddV(Names, W.Text(FString::Printf(TEXT("BagName_%d"), Index), Labels[Index], 15, TextColor, true));
        AddV(Names, W.Text(FString::Printf(TEXT("BagSub_%d"), Index), FinishNames[0], 11, MutedText, false, true),
            FMargin(0, 1, 0, 0));
        if (UButtonSlot* Slot = Cast<UButtonSlot>(Bag->AddChild(Row)))
        {
            Slot->SetPadding(FMargin(14, 7));
            Slot->SetHorizontalAlignment(HAlign_Fill);
            Slot->SetVerticalAlignment(VAlign_Center);
        }
        AddV(BagList, W.Sized(FString::Printf(TEXT("BagSize_%d"), Index), Bag, 0, 58), FMargin(0, 0, 0, 8));
    }

    AddH(Body, W.Gap(TEXT("LeftGap"), 24, 1));

    // ---- Center: live preview and eyes ----
    UVerticalBox* Center = W.Make<UVerticalBox>(TEXT("Center"));
    AddH(Body, Center, FMargin(0), false, VAlign_Top);
    UBorder* PreviewFrame = W.Card(TEXT("PreviewFrame"), FLinearColor(0.040f, 0.052f, 0.085f, 1.0f), 15.0f, FMargin(1));
    AddV(Center, PreviewFrame);
    UBorder* PreviewCard = W.Card(TEXT("PreviewCard"), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), 14.0f, FMargin(0));
    PreviewFrame->SetContent(PreviewCard);
    UOverlay* PreviewStack = W.Make<UOverlay>(TEXT("PreviewStack"));
    PreviewCard->SetContent(PreviewStack);
    UImage* Preview = W.Make<UImage>(TEXT("Preview"));
    FSlateBrush PreviewBrush;
    PreviewBrush.SetResourceObject(Target);
    PreviewBrush.ImageSize = FVector2D(520, 520);
    Preview->SetBrush(PreviewBrush);
    PreviewStack->AddChildToOverlay(W.Sized(TEXT("PreviewSize"), Preview, 520, 520));

    UVerticalBox* TopLeft = W.Make<UVerticalBox>(TEXT("PreviewInfo"));
    UOverlaySlot* TopLeftSlot = PreviewStack->AddChildToOverlay(TopLeft);
    TopLeftSlot->SetPadding(FMargin(20, 16));
    TopLeftSlot->SetHorizontalAlignment(HAlign_Left);
    TopLeftSlot->SetVerticalAlignment(VAlign_Top);
    AddV(TopLeft, W.Text(TEXT("EditingLabel"), Labels[0].ToUpper(), 17, TextColor, true, true));
    UBorder* FinishTint = W.Card(TEXT("FinishTint"), FLinearColor(0, 0, 0, 0), 0.0f, FMargin(0), true);
    FinishTint->SetContent(W.Text(TEXT("FinishValue"), FinishNames[0], 13, FLinearColor::White, false, true));
    FinishTint->SetContentColorAndOpacity(FMath::Lerp(DefaultAccent, FLinearColor::White, 0.35f));
    AddV(TopLeft, FinishTint, FMargin(0, 2, 0, 0), false, HAlign_Left);

    UHorizontalBox* LiveRow = W.Make<UHorizontalBox>(TEXT("LiveRow"));
    UOverlaySlot* LiveSlot = PreviewStack->AddChildToOverlay(LiveRow);
    LiveSlot->SetPadding(FMargin(20, 16));
    LiveSlot->SetHorizontalAlignment(HAlign_Right);
    LiveSlot->SetVerticalAlignment(VAlign_Bottom);
    UBorder* LiveDot = W.Card(TEXT("LiveDot"), FLinearColor(0.10f, 0.75f, 0.35f, 1.0f), 4.0f, FMargin(0));
    AddH(LiveRow, W.Sized(TEXT("LiveDotSize"), LiveDot, 8, 8), FMargin(0, 0, 8, 0));
    AddH(LiveRow, W.Text(TEXT("LiveTag"), TEXT("LIVE PREVIEW"), 11, MutedText, true));

    AddV(Center, W.Gap(TEXT("PreviewGap"), 1, 14));
    UBorder* EyesCard = W.Card(TEXT("EyesCard"), CardColor, 12.0f, FMargin(16, 10));
    AddV(Center, EyesCard);
    UHorizontalBox* EyesRow = W.Make<UHorizontalBox>(TEXT("EyesRow"));
    EyesCard->SetContent(EyesRow);
    AddH(EyesRow, W.Text(TEXT("EyesLabel"), TEXT("EYES"), 13, TextColor, true), FMargin(2, 0, 18, 0), false, VAlign_Center);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        UButton* Eye = W.IconTextButton(FString::Printf(TEXT("Eye_%d"), Index), EyeNames[Index], EyeIcons[Index]);
        AddH(EyesRow, W.Sized(FString::Printf(TEXT("EyeSize_%d"), Index), Eye, 0, 40),
            FMargin(Index == 0 ? 0 : 8, 0, 0, 0), true, VAlign_Center);
    }

    AddH(Body, W.Gap(TEXT("RightGap"), 24, 1));

    // ---- Right: finishes, colors ----
    UVerticalBox* Right = W.Make<UVerticalBox>(TEXT("Right"));
    AddH(Body, Right, FMargin(0), true, VAlign_Fill);

    AddV(Right, W.Section(TEXT("FinishSection"), TEXT("FINISH")), FMargin(4, 0, 0, 10));
    UUniformGridPanel* FinishGrid = W.Make<UUniformGridPanel>(TEXT("FinishGrid"));
    FinishGrid->SetSlotPadding(FMargin(4));
    AddV(Right, FinishGrid);
    const int32 FinishColumns = 7;
    for (int32 Index = 0; Index < NumFinishes; ++Index)
    {
        UButton* Finish = W.Button(FString::Printf(TEXT("Finish_%d"), Index), ButtonColor);
        Finish->SetToolTipText(FText::FromString(FinishNames[Index]));
        UVerticalBox* Content = W.Make<UVerticalBox>(FString::Printf(TEXT("FinishContent_%d"), Index));
        UImage* Thumb = W.Make<UImage>(FString::Printf(TEXT("FinishThumb_%d"), Index));
        Thumb->SetBrushFromTexture(Thumbnails[Index], false);
        AddV(Content, W.Sized(FString::Printf(TEXT("ThumbSize_%d"), Index), Thumb, 74, 74), FMargin(0), false, HAlign_Center);
        UTextBlock* Name = W.Text(FString::Printf(TEXT("FinishName_%d"), Index), FinishNames[Index], 11, TextColor);
        Name->SetJustification(ETextJustify::Center);
        Name->SetAutoWrapText(true);
        Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        AddV(Content, W.Sized(FString::Printf(TEXT("FinishNameSize_%d"), Index), Name, 92, 30), FMargin(0, 6, 0, 0),
            false, HAlign_Center);
        if (UButtonSlot* Slot = Cast<UButtonSlot>(Finish->AddChild(Content)))
        {
            Slot->SetPadding(FMargin(5, 8, 5, 4));
            Slot->SetHorizontalAlignment(HAlign_Center);
            Slot->SetVerticalAlignment(VAlign_Top);
        }
        UUniformGridSlot* Cell = FinishGrid->AddChildToUniformGrid(Finish, Index / FinishColumns, Index % FinishColumns);
        Cell->SetHorizontalAlignment(HAlign_Fill);
        Cell->SetVerticalAlignment(VAlign_Fill);
    }

    AddV(Right, W.Gap(TEXT("ColorGap"), 1, 22));
    AddV(Right, W.Section(TEXT("ColorSection"), TEXT("PLUSH COLOR"),
        TEXT("Picking a color switches this bag to Original Plush.")), FMargin(4, 0, 0, 10));
    UUniformGridPanel* Swatches = W.Make<UUniformGridPanel>(TEXT("Swatches"));
    Swatches->SetSlotPadding(FMargin(4));
    AddV(Right, Swatches);
    const int32 SwatchColumns = 8;
    for (int32 Index = 0; Index < NumSwatches; ++Index)
    {
        // The swatch name only appears while the mouse is over the swatch.
        UOverlay* Cell = W.Make<UOverlay>(FString::Printf(TEXT("SwatchCell_%d"), Index));
        UButton* Swatch = W.Button(FString::Printf(TEXT("Swatch_%d"), Index), SwatchDisplay[Index]);
        Swatch->SetToolTipText(FText::FromString(SwatchNames[Index]));
        UOverlaySlot* ButtonSlot = Cell->AddChildToOverlay(W.Sized(FString::Printf(TEXT("SwatchSize_%d"), Index), Swatch, 0, 46));
        ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
        UTextBlock* Caption = W.Text(FString::Printf(TEXT("SwatchLabel_%d"), Index), SwatchNames[Index], 11,
            FLinearColor::White, true, true);
        Caption->SetJustification(ETextJustify::Center);
        Caption->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Caption->SetShadowOffset(FVector2D(1, 1));
        Caption->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
        Caption->SetVisibility(ESlateVisibility::Hidden);
        UOverlaySlot* CaptionSlot = Cell->AddChildToOverlay(Caption);
        CaptionSlot->SetHorizontalAlignment(HAlign_Center);
        CaptionSlot->SetVerticalAlignment(VAlign_Center);
        CaptionSlot->SetPadding(FMargin(4, 0));
        UUniformGridSlot* GridCell = Swatches->AddChildToUniformGrid(Cell, Index / SwatchColumns, Index % SwatchColumns);
        GridCell->SetHorizontalAlignment(HAlign_Fill);
    }

    AddV(Right, W.Gap(TEXT("CustomGap"), 1, 14));
    UBorder* CustomCard = W.Card(TEXT("CustomCard"), CardColor, 12.0f, FMargin(16, 14));
    AddV(Right, CustomCard);
    UVerticalBox* Custom = W.Make<UVerticalBox>(TEXT("Custom"));
    CustomCard->SetContent(Custom);

    UHorizontalBox* HexRow = W.Make<UHorizontalBox>(TEXT("HexRow"));
    AddV(Custom, HexRow);
    UBorder* Current = W.Card(TEXT("CurrentColor"), FLinearColor::White, 8.0f, FMargin(0), true);
    AddH(HexRow, W.Sized(TEXT("CurrentColorSize"), Current, 40, 40), FMargin(0, 0, 10, 0));
    AddH(HexRow, W.Sized(TEXT("HexSize"), W.TextBox(TEXT("HexInput"), TEXT("#RRGGBB")), 180, 40), FMargin(0, 0, 10, 0));
    UButton* ApplyHex = W.IconButton(TEXT("ApplyHex"), DefaultAccent, CheckIcon, 20);
    ApplyHex->SetToolTipText(FText::FromString(TEXT("Apply this color")));
    AddH(HexRow, W.Sized(TEXT("ApplyHexSize"), ApplyHex, 52, 40));
    AddH(HexRow, W.Gap(TEXT("HexFill"), 1, 1), FMargin(0), true);

    AddV(Custom, W.Gap(TEXT("CustomRowGap"), 1, 10));
    UHorizontalBox* SaveRow = W.Make<UHorizontalBox>(TEXT("SaveRow"));
    AddV(Custom, SaveRow);
    AddH(SaveRow, W.Sized(TEXT("SwatchNameSize"), W.TextBox(TEXT("SwatchNameInput"), TEXT("Swatch name")), 240, 40),
        FMargin(0, 0, 10, 0));
    AddH(SaveRow, W.Sized(TEXT("SaveSwatchSize"),
        W.TextButton(TEXT("SaveSwatch"), TEXT("SAVE TO SWATCH"), ButtonColor, 13, nullptr, true), 0, 40), FMargin(0, 0, 10, 0));
    AddH(SaveRow, W.Sized(TEXT("RestoreSwatchesSize"),
        W.TextButton(TEXT("RestoreSwatches"), TEXT("RESTORE SWATCHES"), ButtonColor, 13, nullptr, true), 0, 40));
    AddH(SaveRow, W.Gap(TEXT("SaveFill"), 1, 1), FMargin(0), true);
    AddV(Custom, W.Text(TEXT("PaletteStatus"),
        TEXT("Name the current color, press Save to swatch, then click a swatch to replace it."), 12, MutedText, false, true),
        FMargin(2, 10, 0, 0));

    // ---- Footer ----
    AddV(Main, W.Gap(TEXT("FooterGap"), 1, 18));
    AddV(Main, W.Sized(TEXT("FooterLineSize"), W.Divider(TEXT("FooterLine")), 0, 1));
    UHorizontalBox* Footer = W.Make<UHorizontalBox>(TEXT("Footer"));
    AddV(Main, Footer, FMargin(0, 16, 0, 0));
    UBorder* SaveDot = W.Card(TEXT("SaveDot"), DefaultAccent, 4.0f, FMargin(0), true);
    AddH(Footer, W.Sized(TEXT("SaveDotSize"), SaveDot, 8, 8), FMargin(2, 0, 10, 0), false, VAlign_Center);
    AddH(Footer, W.Text(TEXT("Status"), TEXT("All changes are saved automatically."), 13, MutedText, false, true),
        FMargin(0), false, VAlign_Center);
    AddH(Footer, W.Gap(TEXT("FooterFill"), 1, 1), FMargin(0), true);
    AddH(Footer, W.TextButton(TEXT("ResetBag"), TEXT("RESET THIS BAG"), ButtonColor, 13), FMargin(0, 0, 10, 0));
    AddH(Footer, W.TextButton(TEXT("ResetAll"), TEXT("RESET ALL"), DangerColor, 13, nullptr, true));

    // ---- Settings popover (top right, under the gear) ----
    UBorder* SettingsFrame = W.Card(TEXT("SettingsPanel"), FLinearColor(0.060f, 0.078f, 0.125f, 1.0f), 15.0f, FMargin(1), true);
    SettingsFrame->SetVisibility(ESlateVisibility::Collapsed);
    UOverlaySlot* SettingsSlot = PanelStack->AddChildToOverlay(SettingsFrame);
    SettingsSlot->SetHorizontalAlignment(HAlign_Right);
    SettingsSlot->SetVerticalAlignment(VAlign_Top);
    SettingsSlot->SetPadding(FMargin(0, 98, 32, 0));
    UBorder* SettingsCard = W.Card(TEXT("SettingsCard"), FLinearColor(0.014f, 0.018f, 0.030f, 1.0f), 14.0f, FMargin(20, 18));
    SettingsFrame->SetContent(W.Sized(TEXT("SettingsWidth"), SettingsCard, 444, 0));
    UVerticalBox* SettingsBox = W.Make<UVerticalBox>(TEXT("SettingsBox"));
    SettingsCard->SetContent(SettingsBox);

    UHorizontalBox* SettingsHead = W.Make<UHorizontalBox>(TEXT("SettingsHead"));
    AddV(SettingsBox, SettingsHead);
    AddH(SettingsHead, W.Text(TEXT("SettingsTitle"), TEXT("SETTINGS"), 15, TextColor, true), FMargin(0), true, VAlign_Center);
    AddH(SettingsHead, W.Sized(TEXT("SettingsDoneSize"), W.TextButton(TEXT("SettingsDone"), TEXT("DONE"), ButtonColor, 12), 0, 34));

    AddV(SettingsBox, W.Text(TEXT("AccentCaption"), TEXT("Accent color"), 12, MutedText, true), FMargin(0, 16, 0, 8));
    UHorizontalBox* AccentRow = W.Make<UHorizontalBox>(TEXT("AccentRow"));
    AddV(SettingsBox, AccentRow);
    for (int32 Index = 0; Index < NumAccents; ++Index)
    {
        UButton* Accent = W.Button(FString::Printf(TEXT("Accent_%d"), Index), AccentLinear(Index));
        Accent->SetToolTipText(FText::FromString(AccentNames[Index]));
        AddH(AccentRow, W.Sized(FString::Printf(TEXT("AccentSize_%d"), Index), Accent, 0, 32),
            FMargin(Index == 0 ? 0 : 8, 0, 0, 0), true);
    }
    UHorizontalBox* AccentHexRow = W.Make<UHorizontalBox>(TEXT("AccentHexRow"));
    AddV(SettingsBox, AccentHexRow, FMargin(0, 10, 0, 0));
    AddH(AccentHexRow, W.Sized(TEXT("AccentHexSize"), W.TextBox(TEXT("AccentHexInput"), TEXT("Custom #RRGGBB")), 0, 38),
        FMargin(0, 0, 10, 0), true);
    UButton* AccentApply = W.IconButton(TEXT("AccentApply"), DefaultAccent, CheckIcon, 18);
    AccentApply->SetToolTipText(FText::FromString(TEXT("Use this accent color")));
    AddH(AccentHexRow, W.Sized(TEXT("AccentApplySize"), AccentApply, 52, 38));

    AddV(SettingsBox, W.Text(TEXT("SizeCaption"), TEXT("Window size"), 12, MutedText, true), FMargin(0, 18, 0, 8));
    UHorizontalBox* SizeRow = W.Make<UHorizontalBox>(TEXT("SizeRow"));
    AddV(SettingsBox, SizeRow);
    for (int32 Index = 0; Index < 4; ++Index)
    {
        AddH(SizeRow, W.Sized(FString::Printf(TEXT("SizeButtonSize_%d"), Index),
            W.TextButton(FString::Printf(TEXT("Size_%d"), Index), SizeNames[Index], ButtonColor, 12), 0, 36),
            FMargin(Index == 0 ? 0 : 8, 0, 0, 0), true);
    }
    UHorizontalBox* SliderRow = W.Make<UHorizontalBox>(TEXT("SliderRow"));
    AddV(SettingsBox, SliderRow, FMargin(0, 12, 0, 0));
    USlider* SizeSlider = W.Make<USlider>(TEXT("SizeSlider"), true);
    SizeSlider->SetMinValue(0.55f);
    SizeSlider->SetMaxValue(1.0f);
    SizeSlider->SetStepSize(0.01f);
    SizeSlider->SetValue(1.0f);
    SizeSlider->SetSliderBarColor(FLinearColor(0.08f, 0.10f, 0.15f, 1.0f));
    AddH(SliderRow, SizeSlider, FMargin(0, 0, 12, 0), true, VAlign_Center);
    AddH(SliderRow, W.Sized(TEXT("SizeValueSize"), W.Text(TEXT("SizeValue"), TEXT("100%"), 13, TextColor, true, true), 48, 0),
        FMargin(0), false, VAlign_Center);
    AddV(SettingsBox, W.Text(TEXT("SettingsHint"), TEXT("Drag the slider to set a custom size."), 11, MutedText, false, true),
        FMargin(0, 6, 0, 0));
    AddV(SettingsBox, W.Sized(TEXT("ResetAppearanceSize"),
        W.TextButton(TEXT("ResetAppearance"), TEXT("RESET APPEARANCE"), ButtonColor, 12), 0, 36), FMargin(0, 16, 0, 0));

    TArray<FString> Errors;
    // Variables used by the logic.
    AddVariable(Blueprint, TEXT("CurrentKey"), StringPin(), Keys[0]);
    AddVariable(Blueprint, TEXT("CurrentDefault"), ColorPin());
    AddVariable(Blueprint, TEXT("Stage"), ObjectPin(StageClass));
    AddVariable(Blueprint, TEXT("Prefs"), ObjectPin(SaveClass));
    AddVariable(Blueprint, TEXT("bRestoreGameInput"), BoolPin());
    AddVariable(Blueprint, TEXT("bResetArmed"), BoolPin());
    AddVariable(Blueprint, TEXT("bPaletteArmed"), BoolPin());
    AddVariable(Blueprint, TEXT("bPickingSlot"), BoolPin());
    AddVariable(Blueprint, TEXT("bPaletteCustom"), BoolPin());
    AddVariable(Blueprint, TEXT("bSettingsOpen"), BoolPin());
    AddVariable(Blueprint, TEXT("PendingTint"), ColorPin());
    AddVariable(Blueprint, TEXT("PendingName"), StringPin());
    AddVariable(Blueprint, TEXT("Accent"), ColorPin(), FBlahajGraph::Color(DefaultAccent));
    AddVariable(Blueprint, TEXT("UIScale"), RealPin(), TEXT("1.0"));
    AddVariable(Blueprint, TEXT("SizePreset"), IntPin(), TEXT("2"));
    for (int32 Index = 0; Index < NumSwatches; ++Index)
    {
        AddVariable(Blueprint, SwatchTintVar(Index), ColorPin(), FBlahajGraph::Color(SwatchTints[Index]));
        AddVariable(Blueprint, SwatchNameVar(Index), StringPin(), SwatchNames[Index]);
    }
    if (!Compile(Blueprint, Errors, TEXT("layout")))
    {
        Error = Joined(Errors);
        return nullptr;
    }

    // ---------------- Logic ----------------
    // Note: the MPC getters are impure, so every value must be read (node created) before the node that uses it.
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    FBlahajGraph G(Blueprint, Graph, Errors);
    UClass* Material = UMaterialInterface::StaticClass();

    auto* SelectBag = G.Custom(TEXT("SelectBag"), {
        { TEXT("Key"), StringPin() }, { TEXT("DefaultColor"), ColorPin() },
        { TEXT("Material"), ObjectPin(Material) }, { TEXT("Label"), TextPin() } });
    auto* SetFinish = G.Custom(TEXT("SetFinish"), { { TEXT("Index"), IntPin() } });
    auto* SetEyes = G.Custom(TEXT("SetEyes"), { { TEXT("Index"), IntPin() } });
    auto* ApplyColor = G.Custom(TEXT("ApplyColor"), { { TEXT("Tint"), ColorPin() } });
    auto* ApplyHexColor = G.Custom(TEXT("ApplyHexColor"));
    auto* ApplyAccentHex = G.Custom(TEXT("ApplyAccentHex"));
    auto* Refresh = G.Custom(TEXT("Refresh"));
    auto* RefreshSwatches = G.Custom(TEXT("RefreshSwatches"));
    auto* LoadPrefs = G.Custom(TEXT("LoadPrefs"));
    auto* ApplyTheme = G.Custom(TEXT("ApplyTheme"));
    auto* ApplyScale = G.Custom(TEXT("ApplyScale"));
    auto* SetSettingsOpen = G.Custom(TEXT("SetSettingsOpen"), { { TEXT("bOpen"), BoolPin() } });
    auto* SaveSettings = G.Custom(TEXT("SaveSettings"));
    auto* CloseCustomizer = G.Custom(TEXT("CloseCustomizer"));
    if (!Compile(Blueprint, Errors, TEXT("events")))
    {
        Error = Joined(Errors);
        return nullptr;
    }

    // Small pure helpers.
    auto Half = [&](UEdGraphPin* Tint)
    {
        // Plush tints are 2x linear; halve RGB (not alpha) for display.
        auto* Node = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Multiply_LinearColorLinearColor"), false);
        G.Link(Tint, G.In(Node, TEXT("A")));
        G.Lit(Node, TEXT("B"), TEXT("(R=0.5,G=0.5,B=0.5,A=1.0)"));
        return G.Out(Node);
    };
    auto Light = [&](UEdGraphPin* Color)   // lighter accent for text
    {
        auto* Node = G.Call(UKismetMathLibrary::StaticClass(), TEXT("LinearColorLerp"), false);
        G.Link(Color, G.In(Node, TEXT("A")));
        G.Lit(Node, TEXT("B"), TEXT("(R=1.0,G=1.0,B=1.0,A=1.0)"));
        G.Lit(Node, TEXT("Alpha"), TEXT("0.35"));
        return G.Out(Node);
    };
    auto ToText = [&](UEdGraphPin* String)
    {
        auto* Node = G.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_StringToText"), false);
        G.Link(String, G.In(Node, TEXT("InString")));
        return G.Out(Node);
    };
    auto HexOf = [&](UEdGraphPin* Tint)   // "#RRGGBB" of a plush tint (exact sRGB, so it round-trips)
    {
        auto* Hex = G.Call(UKismetMathLibrary::StaticClass(), TEXT("ToHex_LinearColor"), false);
        G.Link(Half(Tint), G.In(Hex, TEXT("InColor")));
        auto* Six = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Left"), false);
        G.Link(G.Out(Hex), G.In(Six, TEXT("SourceString")));
        G.Lit(Six, TEXT("Count"), TEXT("6"));
        auto* Hash = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), false);
        G.Lit(Hash, TEXT("A"), TEXT("#"));
        G.Link(G.Out(Six), G.In(Hash, TEXT("B")));
        return G.Out(Hash);
    };
    auto RoundOf = [&](UEdGraphPin* Value)
    {
        auto* Node = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), false);
        G.Link(Value, G.In(Node, TEXT("A")));
        return G.Out(Node);
    };
    auto FinishName = [&](UEdGraphPin* Rounded)   // rounded finish index -> display name
    {
        UEdGraphPin* Result = nullptr;
        for (int32 Index = 1; Index < NumFinishes; ++Index)
        {
            auto* Select = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), false);
            G.Lit(Select, TEXT("A"), FinishNames[Index]);
            if (Result)
                G.Link(Result, G.In(Select, TEXT("B")));
            else
                G.Lit(Select, TEXT("B"), FinishNames[0]);
            G.Link(IntLiteral(G, Rounded, Index, TEXT("EqualEqual_IntInt")), G.In(Select, TEXT("bPickA")));
            Result = G.Out(Select);
        }
        return Result;
    };
    auto ChipTexture = [&](UEdGraphPin* Rounded)   // rounded finish index -> chip texture
    {
        UEdGraphPin* Result = nullptr;
        for (int32 Index = 1; Index < NumFinishes; ++Index)
        {
            auto* Select = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectObject"), false);
            G.LitObj(Select, TEXT("A"), Chips[Index]);
            if (Result)
                G.Link(Result, G.In(Select, TEXT("B")));
            else
                G.LitObj(Select, TEXT("B"), Chips[0]);
            G.Link(IntLiteral(G, Rounded, Index, TEXT("EqualEqual_IntInt")), G.In(Select, TEXT("bSelectA")));
            Result = G.Out(Select);
        }
        return Result;
    };
    auto SetTextTo = [&](const FString& Widget, UEdGraphPin* Text)
    {
        auto* Set = G.Call(UTextBlock::StaticClass(), TEXT("SetText"));
        G.Link(WidgetRef(G, Widget), G.In(Set, UEdGraphSchema_K2::PN_Self));
        G.Link(Text, G.In(Set, TEXT("InText")));
    };
    auto Highlight = [&](const FString& Button, UEdGraphPin* bSelected)   // accent when selected
    {
        auto* Select = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), false);
        G.Link(G.Get(TEXT("Accent")), G.In(Select, TEXT("A")));
        G.Lit(Select, TEXT("B"), FBlahajGraph::Color(ButtonColor));
        G.Link(bSelected, G.In(Select, TEXT("bPickA")));
        auto* Set = G.Call(UButton::StaticClass(), TEXT("SetBackgroundColor"));
        G.Link(WidgetRef(G, Button), G.In(Set, UEdGraphSchema_K2::PN_Self));
        G.Link(G.Out(Select), G.In(Set, TEXT("InBackgroundColor")));
    };
    auto SetVisible = [&](const FString& Widget, const TCHAR* Visibility)
    {
        auto* Set = G.Call(UWidget::StaticClass(), TEXT("SetVisibility"));
        G.Link(WidgetRef(G, Widget), G.In(Set, UEdGraphSchema_K2::PN_Self));
        G.Lit(Set, TEXT("InVisibility"), Visibility);
    };
    auto CurrentName = [&](const TCHAR* Suffix) { return DynamicName(G, G.Get(TEXT("CurrentKey")), Suffix); };
    // "#RRGGBB" in a text box -> (valid, linear color), using the exact sRGB curve.
    auto ParseHex = [&](const FString& Box, UEdGraphPin*& OutValid) -> UEdGraphPin*
    {
        auto* GetText = G.Call(UEditableTextBox::StaticClass(), TEXT("GetText"), false);
        G.Link(G.Get(FName(*Box)), G.In(GetText, UEdGraphSchema_K2::PN_Self));
        auto* ToString = G.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), false);
        G.Link(G.Out(GetText), G.In(ToString, TEXT("InText")));
        UEdGraphPin* Str = G.Out(ToString);
        for (const TCHAR* Junk : { TEXT("#"), TEXT(" ") })
        {
            auto* Replace = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Replace"), false);
            G.Link(Str, G.In(Replace, TEXT("SourceString")));
            G.Lit(Replace, TEXT("From"), Junk);
            G.Lit(Replace, TEXT("To"), TEXT(""));
            Str = G.Out(Replace);
        }
        auto* Upper = G.Call(UKismetStringLibrary::StaticClass(), TEXT("ToUpper"), false);
        G.Link(Str, G.In(Upper, TEXT("SourceString")));
        Str = G.Out(Upper);
        auto* Len = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Len"), false);
        G.Link(Str, G.In(Len, TEXT("S")));
        UEdGraphPin* SixLong = IntLiteral(G, G.Out(Len), 6, TEXT("EqualEqual_IntInt"));
        UEdGraphPin* Digits[6];
        UEdGraphPin* Lowest = nullptr;
        for (int32 Index = 0; Index < 6; ++Index)
        {
            auto* Mid = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Mid"), false);
            G.Link(Str, G.In(Mid, TEXT("SourceString")));
            G.Lit(Mid, TEXT("Start"), FString::FromInt(Index));
            G.Lit(Mid, TEXT("Count"), TEXT("1"));
            auto* Find = G.Call(UKismetStringLibrary::StaticClass(), TEXT("FindSubstring"), false);
            G.Lit(Find, TEXT("SearchIn"), TEXT("0123456789ABCDEF"));
            G.Link(G.Out(Mid), G.In(Find, TEXT("Substring")));
            G.Lit(Find, TEXT("bUseCase"), TEXT("true"));
            G.Lit(Find, TEXT("StartPosition"), TEXT("0"));
            Digits[Index] = G.Out(Find);
            if (!Lowest)
            {
                Lowest = Digits[Index];
            }
            else
            {
                auto* Min = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Min"), false);
                G.Link(Lowest, G.In(Min, TEXT("A")));
                G.Link(Digits[Index], G.In(Min, TEXT("B")));
                Lowest = G.Out(Min);
            }
        }
        auto* AllHex = G.Call(UKismetMathLibrary::StaticClass(), TEXT("GreaterEqual_IntInt"), false);
        G.Link(Lowest, G.In(AllHex, TEXT("A")));
        G.Lit(AllHex, TEXT("B"), TEXT("0"));
        auto* Ok = G.Call(UKismetMathLibrary::StaticClass(), TEXT("BooleanAND"), false);
        G.Link(SixLong, G.In(Ok, TEXT("A")));
        G.Link(G.Out(AllHex), G.In(Ok, TEXT("B")));
        OutValid = G.Out(Ok);

        UEdGraphPin* Channels[3];
        for (int32 Channel = 0; Channel < 3; ++Channel)
        {
            UEdGraphPin* High = IntLiteral(G, Digits[Channel * 2], 16, TEXT("Multiply_IntInt"));
            auto* Sum = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Add_IntInt"), false);
            G.Link(High, G.In(Sum, TEXT("A")));
            G.Link(Digits[Channel * 2 + 1], G.In(Sum, TEXT("B")));
            auto* ToReal = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToDouble"), false);
            G.Link(G.Out(Sum), G.In(ToReal, TEXT("InInt")));
            auto* Unit = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Divide_DoubleDouble"), false);
            G.Link(G.Out(ToReal), G.In(Unit, TEXT("A")));
            G.Lit(Unit, TEXT("B"), TEXT("255.0"));
            UEdGraphPin* C = G.Out(Unit);
            // sRGB -> linear: c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ^ 2.4
            auto* LowPart = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Divide_DoubleDouble"), false);
            G.Link(C, G.In(LowPart, TEXT("A")));
            G.Lit(LowPart, TEXT("B"), TEXT("12.92"));
            auto* Shift = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Add_DoubleDouble"), false);
            G.Link(C, G.In(Shift, TEXT("A")));
            G.Lit(Shift, TEXT("B"), TEXT("0.055"));
            auto* Norm = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Divide_DoubleDouble"), false);
            G.Link(G.Out(Shift), G.In(Norm, TEXT("A")));
            G.Lit(Norm, TEXT("B"), TEXT("1.055"));
            auto* HighPart = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MultiplyMultiply_FloatFloat"), false);
            G.Link(G.Out(Norm), G.In(HighPart, TEXT("Base")));
            G.Lit(HighPart, TEXT("Exp"), TEXT("2.4"));
            auto* IsLow = G.Call(UKismetMathLibrary::StaticClass(), TEXT("LessEqual_DoubleDouble"), false);
            G.Link(C, G.In(IsLow, TEXT("A")));
            G.Lit(IsLow, TEXT("B"), TEXT("0.04045"));
            auto* Pick = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"), false);
            G.Link(G.Out(LowPart), G.In(Pick, TEXT("A")));
            G.Link(G.Out(HighPart), G.In(Pick, TEXT("B")));
            G.Link(G.Out(IsLow), G.In(Pick, TEXT("bPickA")));
            Channels[Channel] = G.Out(Pick);
        }
        auto* Make = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeColor"), false);
        G.Link(Channels[0], G.In(Make, TEXT("R")));
        G.Link(Channels[1], G.In(Make, TEXT("G")));
        G.Link(Channels[2], G.In(Make, TEXT("B")));
        G.Lit(Make, TEXT("A"), TEXT("1.0"));
        return G.Out(Make);
    };

    auto CallSelectBag = [&](int32 Index)
    {
        auto* Call = G.CallSelf(TEXT("SelectBag"));
        G.Lit(Call, TEXT("Key"), Keys[Index]);
        G.Lit(Call, TEXT("DefaultColor"), FBlahajGraph::Color(Defaults[Index]));
        G.LitObj(Call, TEXT("Material"), Materials[Index]);
        G.LitText(Call, TEXT("Label"), Labels[Index].ToUpper());
    };

    // Construct: take the mouse if the game had it hidden, spawn the preview stage, load preferences.
    auto* Construct = G.Override(UUserWidget::StaticClass(), TEXT("Construct"));
    G.Begin(Construct, 0, 0);
    auto* Owner = G.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"), false);
    UEdGraphPin* PC = G.Out(Owner);
    UEdGraphPin* CursorShown = G.GetFrom(APlayerController::StaticClass(), TEXT("bShowMouseCursor"), PC);
    auto* Not = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), false);
    G.Link(CursorShown, G.In(Not, TEXT("A")));
    G.Set(TEXT("bRestoreGameInput"), G.Out(Not));
    auto* TakeMouse = G.Branch(G.Get(TEXT("bRestoreGameInput")));
    G.Cur = G.ThenOut(TakeMouse);
    auto* Mode = G.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameAndUIEx"));
    G.Link(PC, G.In(Mode, TEXT("PlayerController")));
    G.Link(G.Self(), G.In(Mode, TEXT("InWidgetToFocus")));
    G.Lit(Mode, TEXT("InMouseLockMode"), TEXT("DoNotLock"));
    G.SetOnLit(APlayerController::StaticClass(), TEXT("bShowMouseCursor"), PC, TEXT("true"));
    UEdGraphPin* AfterMouse = G.Cur;
    G.Mark(TEXT("widget: construct"));
    auto* Transform = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"), false);
    G.Lit(Transform, TEXT("Location"), FString::Printf(TEXT("%f,%f,%f"), StageLocation.X, StageLocation.Y, StageLocation.Z));
    G.Lit(Transform, TEXT("Scale"), TEXT("1.0,1.0,1.0"));
    G.Cur = nullptr;
    auto* BeginSpawn = G.Call(UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"));
    G.Link(AfterMouse, G.ExecIn(BeginSpawn));
    G.Link(G.ElseOut(TakeMouse), G.ExecIn(BeginSpawn));
    G.LitObj(BeginSpawn, TEXT("ActorClass"), StageClass);
    G.Link(G.Out(Transform), G.In(BeginSpawn, TEXT("SpawnTransform")));
    G.Lit(BeginSpawn, TEXT("CollisionHandlingOverride"), TEXT("AlwaysSpawn"));
    auto* FinishSpawn = G.Call(UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"));
    G.Link(G.Out(BeginSpawn), G.In(FinishSpawn, TEXT("Actor")));
    G.Link(G.Out(Transform), G.In(FinishSpawn, TEXT("SpawnTransform")));
    auto* AsStage = G.Cast(StageClass, G.Out(FinishSpawn));
    G.Set(TEXT("Stage"), AsStage->GetCastResultPin());
    G.CallSelf(TEXT("LoadPrefs"));
    G.CallSelf(TEXT("RefreshSwatches"));
    G.CallSelf(TEXT("ApplyTheme"));
    CallSelectBag(0);

    G.Mark(TEXT("widget: prefs"));
    // LoadPrefs: saved swatches (if customized) and appearance (if saved).
    G.Begin(LoadPrefs, 0, 900);
    {
        auto* HasSave = G.Call(UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"));
        G.Lit(HasSave, TEXT("SlotName"), SlotName);
        G.Lit(HasSave, TEXT("UserIndex"), TEXT("0"));
        auto* Found = G.Branch(G.Out(HasSave));
        G.Cur = G.ThenOut(Found);
        auto* Load = G.Call(UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"));
        G.Lit(Load, TEXT("SlotName"), SlotName);
        G.Lit(Load, TEXT("UserIndex"), TEXT("0"));
        auto* AsSave = G.Cast(SaveClass, G.Out(Load));
        G.Set(TEXT("Prefs"), AsSave->GetCastResultPin());
        UEdGraphPin* Save = G.Get(TEXT("Prefs"));
        auto* IsCustom = G.Branch(G.GetFrom(SaveClass, TEXT("bPaletteCustom"), Save));
        G.Cur = G.ThenOut(IsCustom);
        for (int32 Index = 0; Index < NumSwatches; ++Index)
        {
            G.Set(SwatchTintVar(Index), G.GetFrom(SaveClass, SwatchTintVar(Index), Save));
            G.Set(SwatchNameVar(Index), G.GetFrom(SaveClass, SwatchNameVar(Index), Save));
        }
        G.SetLit(TEXT("bPaletteCustom"), TEXT("true"));
        UEdGraphPin* PaletteDone = G.Cur;
        G.Cur = nullptr;
        auto* HasLook = G.Branch(G.GetFrom(SaveClass, TEXT("bAppearanceSaved"), Save));
        G.Link(PaletteDone, G.ExecIn(HasLook));
        G.Link(G.ElseOut(IsCustom), G.ExecIn(HasLook));
        G.Cur = G.ThenOut(HasLook);
        G.Set(TEXT("Accent"), G.GetFrom(SaveClass, TEXT("AccentColor"), Save));
        G.Set(TEXT("UIScale"), G.GetFrom(SaveClass, TEXT("UIScale"), Save));
        G.Set(TEXT("SizePreset"), G.GetFrom(SaveClass, TEXT("SizePreset"), Save));
    }

    G.Mark(TEXT("widget: theme"));
    // ApplyTheme: accent everywhere it is used, then the size.
    G.Begin(ApplyTheme, 0, 1900);
    {
        auto* Strip = G.Call(UBorder::StaticClass(), TEXT("SetBrushColor"));
        G.Link(WidgetRef(G, TEXT("AccentStrip")), G.In(Strip, UEdGraphSchema_K2::PN_Self));
        G.Link(G.Get(TEXT("Accent")), G.In(Strip, TEXT("InBrushColor")));
        auto* Dot = G.Call(UBorder::StaticClass(), TEXT("SetBrushColor"));
        G.Link(WidgetRef(G, TEXT("SaveDot")), G.In(Dot, UEdGraphSchema_K2::PN_Self));
        G.Link(G.Get(TEXT("Accent")), G.In(Dot, TEXT("InBrushColor")));
        for (const TCHAR* Tinted : { TEXT("TitleTint"), TEXT("FinishTint") })
        {
            auto* Tint = G.Call(UBorder::StaticClass(), TEXT("SetContentColorAndOpacity"));
            G.Link(WidgetRef(G, Tinted), G.In(Tint, UEdGraphSchema_K2::PN_Self));
            G.Link(Light(G.Get(TEXT("Accent"))), G.In(Tint, TEXT("InContentColorAndOpacity")));
        }
        for (const TCHAR* Filled : { TEXT("ApplyHex"), TEXT("AccentApply") })
        {
            auto* Fill = G.Call(UButton::StaticClass(), TEXT("SetBackgroundColor"));
            G.Link(WidgetRef(G, Filled), G.In(Fill, UEdGraphSchema_K2::PN_Self));
            G.Link(G.Get(TEXT("Accent")), G.In(Fill, TEXT("InBackgroundColor")));
        }
        auto* Handle = G.Call(USlider::StaticClass(), TEXT("SetSliderHandleColor"));
        G.Link(WidgetRef(G, TEXT("SizeSlider")), G.In(Handle, UEdGraphSchema_K2::PN_Self));
        G.Link(Light(G.Get(TEXT("Accent"))), G.In(Handle, TEXT("InValue")));
        auto* Value = G.Call(USlider::StaticClass(), TEXT("SetValue"));
        G.Link(WidgetRef(G, TEXT("SizeSlider")), G.In(Value, UEdGraphSchema_K2::PN_Self));
        G.Link(G.Get(TEXT("UIScale")), G.In(Value, TEXT("InValue")));
        G.CallSelf(TEXT("ApplyScale"));
        G.CallSelf(TEXT("Refresh"));
    }

    // ApplyScale: scale the whole panel and sync the size controls.
    G.Begin(ApplyScale, 0, 2500);
    {
        auto* Vec = G.Call(UKismetMathLibrary::StaticClass(), TEXT("MakeVector2D"), false);
        G.Link(G.Get(TEXT("UIScale")), G.In(Vec, TEXT("X")));
        G.Link(G.Get(TEXT("UIScale")), G.In(Vec, TEXT("Y")));
        auto* Scale = G.Call(UWidget::StaticClass(), TEXT("SetRenderScale"));
        G.Link(WidgetRef(G, TEXT("Frame")), G.In(Scale, UEdGraphSchema_K2::PN_Self));
        G.Link(G.Out(Vec), G.In(Scale, TEXT("Scale")));
        auto* Percent = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Multiply_DoubleDouble"), false);
        G.Link(G.Get(TEXT("UIScale")), G.In(Percent, TEXT("A")));
        G.Lit(Percent, TEXT("B"), TEXT("100.0"));
        auto* AsString = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"), false);
        G.Link(RoundOf(G.Out(Percent)), G.In(AsString, TEXT("InInt")));
        auto* WithSign = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), false);
        G.Link(G.Out(AsString), G.In(WithSign, TEXT("A")));
        G.Lit(WithSign, TEXT("B"), TEXT("%"));
        SetTextTo(TEXT("SizeValue"), ToText(G.Out(WithSign)));
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Highlight(FString::Printf(TEXT("Size_%d"), Index), IntLiteral(G, G.Get(TEXT("SizePreset")), Index, TEXT("EqualEqual_IntInt")));
        }
    }

    G.Mark(TEXT("widget: settings"));
    {
        auto* Gear = BoundEvent(G, Blueprint, TEXT("SettingsButton"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Gear, 0, 3000);
        auto* Toggle = G.CallSelf(TEXT("SetSettingsOpen"));
        auto* Flip = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Not_PreBool"), false);
        G.Link(G.Get(TEXT("bSettingsOpen")), G.In(Flip, TEXT("A")));
        G.Link(G.Out(Flip), G.In(Toggle, TEXT("bOpen")));

        auto* Done = BoundEvent(G, Blueprint, TEXT("SettingsDone"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Done, 0, 3200);
        auto* CloseIt = G.CallSelf(TEXT("SetSettingsOpen"));
        G.Lit(CloseIt, TEXT("bOpen"), TEXT("false"));

        G.Begin(SetSettingsOpen, 0, 3400);
        G.Set(TEXT("bSettingsOpen"), G.Out(SetSettingsOpen, TEXT("bOpen")));
        auto* Open = G.Branch(G.Get(TEXT("bSettingsOpen")));
        G.Cur = G.ThenOut(Open);
        SetVisible(TEXT("SettingsPanel"), TEXT("Visible"));
        G.Cur = G.ElseOut(Open);
        SetVisible(TEXT("SettingsPanel"), TEXT("Collapsed"));

        for (int32 Index = 0; Index < NumAccents; ++Index)
        {
            auto* Click = BoundEvent(G, Blueprint, FName(*FString::Printf(TEXT("Accent_%d"), Index)), UButton::StaticClass(), TEXT("OnClicked"));
            G.Begin(Click, 0, 3700 + Index * 200);
            G.SetLit(TEXT("Accent"), FBlahajGraph::Color(AccentLinear(Index)));
            G.CallSelf(TEXT("ApplyTheme"));
            G.CallSelf(TEXT("SaveSettings"));
        }
        auto* AccentClick = BoundEvent(G, Blueprint, TEXT("AccentApply"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(AccentClick, 0, 5400);
        G.CallSelf(TEXT("ApplyAccentHex"));
        auto* AccentCommit = BoundEvent(G, Blueprint, TEXT("AccentHexInput"), UEditableTextBox::StaticClass(), TEXT("OnTextCommitted"));
        G.Begin(AccentCommit, 0, 5600);
        G.CallSelf(TEXT("ApplyAccentHex"));

        G.Begin(ApplyAccentHex, 0, 5800);
        UEdGraphPin* Valid = nullptr;
        UEdGraphPin* Parsed = ParseHex(TEXT("AccentHexInput"), Valid);
        auto* Check = G.Branch(Valid);
        G.Cur = G.ThenOut(Check);
        G.Set(TEXT("Accent"), Parsed);
        G.CallSelf(TEXT("ApplyTheme"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("SettingsHint"), TEXT("Accent color updated."));
        G.Cur = G.ElseOut(Check);
        SetLabel(G, TEXT("SettingsHint"), TEXT("Use 6 hex digits, like #8B5CF6."));

        for (int32 Index = 0; Index < 3; ++Index)
        {
            auto* Click = BoundEvent(G, Blueprint, FName(*FString::Printf(TEXT("Size_%d"), Index)), UButton::StaticClass(), TEXT("OnClicked"));
            G.Begin(Click, 0, 6800 + Index * 300);
            G.SetLit(TEXT("UIScale"), FString::SanitizeFloat(SizeScales[Index]));
            G.SetLit(TEXT("SizePreset"), FString::FromInt(Index));
            auto* Value = G.Call(USlider::StaticClass(), TEXT("SetValue"));
            G.Link(WidgetRef(G, TEXT("SizeSlider")), G.In(Value, UEdGraphSchema_K2::PN_Self));
            G.Link(G.Get(TEXT("UIScale")), G.In(Value, TEXT("InValue")));
            G.CallSelf(TEXT("ApplyScale"));
            G.CallSelf(TEXT("SaveSettings"));
        }
        auto* CustomSize = BoundEvent(G, Blueprint, TEXT("Size_3"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(CustomSize, 0, 7800);
        G.SetLit(TEXT("SizePreset"), TEXT("3"));
        G.CallSelf(TEXT("ApplyScale"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("SettingsHint"), TEXT("Drag the slider to set a custom size."));

        auto* Slide = BoundEvent(G, Blueprint, TEXT("SizeSlider"), USlider::StaticClass(), TEXT("OnValueChanged"));
        G.Begin(Slide, 0, 8100);
        G.Set(TEXT("UIScale"), G.Out(Slide, TEXT("Value")));
        G.SetLit(TEXT("SizePreset"), TEXT("3"));
        G.CallSelf(TEXT("ApplyScale"));
        auto* Released = BoundEvent(G, Blueprint, TEXT("SizeSlider"), USlider::StaticClass(), TEXT("OnMouseCaptureEnd"));
        G.Begin(Released, 0, 8400);
        G.CallSelf(TEXT("SaveSettings"));

        auto* ResetLook = BoundEvent(G, Blueprint, TEXT("ResetAppearance"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(ResetLook, 0, 8700);
        G.SetLit(TEXT("Accent"), FBlahajGraph::Color(DefaultAccent));
        G.SetLit(TEXT("UIScale"), TEXT("1.0"));
        G.SetLit(TEXT("SizePreset"), TEXT("2"));
        G.CallSelf(TEXT("ApplyTheme"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("SettingsHint"), TEXT("Back to the default blue at Large size."));
    }

    G.Mark(TEXT("widget: bag tabs"));
    for (int32 Index = 0; Index < NumBags; ++Index)
    {
        auto* Click = BoundEvent(G, Blueprint, FName(*FString::Printf(TEXT("Bag_%d"), Index)), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 9200 + Index * 260);
        CallSelectBag(Index);
    }

    G.Mark(TEXT("widget: SelectBag"));
    G.Begin(SelectBag, 0, 11500);
    G.Set(TEXT("CurrentKey"), G.Out(SelectBag, TEXT("Key")));
    G.Set(TEXT("CurrentDefault"), G.Out(SelectBag, TEXT("DefaultColor")));
    G.SetLit(TEXT("bResetArmed"), TEXT("false"));
    SetLabel(G, TEXT("ResetAllText"), TEXT("RESET ALL"));
    SetTextTo(TEXT("EditingLabel"), G.Out(SelectBag, TEXT("Label")));
    auto* StageMat = G.Call(StageClass, TEXT("SetPreviewMaterial"));
    G.Link(G.Get(TEXT("Stage")), G.In(StageMat, UEdGraphSchema_K2::PN_Self));
    G.Link(G.Out(SelectBag, TEXT("Material")), G.In(StageMat, TEXT("Material")));
    G.CallSelf(TEXT("Refresh"));

    G.Mark(TEXT("widget: finishes"));
    for (int32 Index = 0; Index < NumFinishes; ++Index)
    {
        auto* Click = BoundEvent(G, Blueprint, FName(*FString::Printf(TEXT("Finish_%d"), Index)), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 12200 + Index * 220);
        auto* Call = G.CallSelf(TEXT("SetFinish"));
        G.Lit(Call, TEXT("Index"), FString::FromInt(Index));
    }
    G.Begin(SetFinish, 0, 15400);
    SetScalar(G, MPC, CurrentName(TEXT("Finish")), G.Out(SetFinish, TEXT("Index")));
    G.CallSelf(TEXT("Refresh"));
    G.CallSelf(TEXT("SaveSettings"));

    G.Mark(TEXT("widget: eyes"));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Click = BoundEvent(G, Blueprint, FName(*FString::Printf(TEXT("Eye_%d"), Index)), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 15800 + Index * 220);
        auto* Call = G.CallSelf(TEXT("SetEyes"));
        G.Lit(Call, TEXT("Index"), FString::FromInt(Index));
    }
    G.Begin(SetEyes, 0, 16500);
    SetScalar(G, MPC, CurrentName(TEXT("Eyes")), G.Out(SetEyes, TEXT("Index")));
    G.CallSelf(TEXT("Refresh"));
    G.CallSelf(TEXT("SaveSettings"));

    G.Mark(TEXT("widget: swatches"));
    // Swatch click: apply it, or store the pending color in it while "Save to swatch" is armed.
    // Hovering shows the swatch's name on top of it.
    for (int32 Index = 0; Index < NumSwatches; ++Index)
    {
        const FName SwatchName(*FString::Printf(TEXT("Swatch_%d"), Index));
        const FString Label = FString::Printf(TEXT("SwatchLabel_%d"), Index);
        auto* Hover = BoundEvent(G, Blueprint, SwatchName, UButton::StaticClass(), TEXT("OnHovered"));
        G.Begin(Hover, 0, 17000 + Index * 600);
        SetVisible(Label, TEXT("HitTestInvisible"));
        auto* Unhover = BoundEvent(G, Blueprint, SwatchName, UButton::StaticClass(), TEXT("OnUnhovered"));
        G.Begin(Unhover, 0, 17150 + Index * 600);
        SetVisible(Label, TEXT("Hidden"));

        auto* Click = BoundEvent(G, Blueprint, SwatchName, UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 17300 + Index * 600);
        auto* Picking = G.Branch(G.Get(TEXT("bPickingSlot")));
        G.Cur = G.ThenOut(Picking);
        G.Set(SwatchTintVar(Index), G.Get(TEXT("PendingTint")));
        G.Set(SwatchNameVar(Index), G.Get(TEXT("PendingName")));
        G.SetLit(TEXT("bPaletteCustom"), TEXT("true"));
        G.SetLit(TEXT("bPickingSlot"), TEXT("false"));
        SetLabel(G, TEXT("SaveSwatchText"), TEXT("SAVE TO SWATCH"));
        G.CallSelf(TEXT("RefreshSwatches"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("PaletteStatus"), FString::Printf(TEXT("Saved into swatch %d."), Index + 1));
        G.Cur = G.ElseOut(Picking);
        auto* Apply = G.CallSelf(TEXT("ApplyColor"));
        G.Link(G.Get(SwatchTintVar(Index)), G.In(Apply, TEXT("Tint")));
    }

    // ApplyColor: color implies Original Plush.
    G.Begin(ApplyColor, 0, 27000);
    SetVector(G, MPC, CurrentName(TEXT("Color")), G.Out(ApplyColor, TEXT("Tint")));
    SetScalar(G, MPC, CurrentName(TEXT("Finish")), nullptr, TEXT("0.0"));
    G.CallSelf(TEXT("Refresh"));
    G.CallSelf(TEXT("SaveSettings"));

    // Hex input: check button and Enter.
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("ApplyHex"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 27400);
        G.CallSelf(TEXT("ApplyHexColor"));
        auto* Commit = BoundEvent(G, Blueprint, TEXT("HexInput"), UEditableTextBox::StaticClass(), TEXT("OnTextCommitted"));
        G.Begin(Commit, 0, 27600);
        G.CallSelf(TEXT("ApplyHexColor"));
    }

    G.Mark(TEXT("widget: hex"));
    G.Begin(ApplyHexColor, 0, 27800);
    {
        UEdGraphPin* Valid = nullptr;
        UEdGraphPin* Linear = ParseHex(TEXT("HexInput"), Valid);
        auto* Double = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Multiply_LinearColorLinearColor"), false);
        G.Link(Linear, G.In(Double, TEXT("A")));
        G.Lit(Double, TEXT("B"), TEXT("(R=2.0,G=2.0,B=2.0,A=1.0)"));
        auto* Check = G.Branch(Valid);
        G.Cur = G.ThenOut(Check);
        auto* Apply = G.CallSelf(TEXT("ApplyColor"));
        G.Link(G.Out(Double), G.In(Apply, TEXT("Tint")));
        SetLabel(G, TEXT("PaletteStatus"), TEXT("Color applied. Name it and press Save to swatch to keep it."));
        G.Cur = G.ElseOut(Check);
        SetLabel(G, TEXT("PaletteStatus"), TEXT("Use 6 hex digits, like #4A90D9."));
    }

    G.Mark(TEXT("widget: save swatch"));
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("SaveSwatch"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 30000);
        auto* Picking = G.Branch(G.Get(TEXT("bPickingSlot")));
        G.Cur = G.ThenOut(Picking);
        G.SetLit(TEXT("bPickingSlot"), TEXT("false"));
        SetLabel(G, TEXT("SaveSwatchText"), TEXT("SAVE TO SWATCH"));
        SetLabel(G, TEXT("PaletteStatus"), TEXT("Cancelled."));

        G.Cur = G.ElseOut(Picking);
        UEdGraphPin* Tint = GetVector(G, MPC, CurrentName(TEXT("Color")));
        G.Set(TEXT("PendingTint"), Tint);
        auto* GetText = G.Call(UEditableTextBox::StaticClass(), TEXT("GetText"), false);
        G.Link(G.Get(TEXT("SwatchNameInput")), G.In(GetText, UEdGraphSchema_K2::PN_Self));
        auto* ToString = G.Call(UKismetTextLibrary::StaticClass(), TEXT("Conv_TextToString"), false);
        G.Link(G.Out(GetText), G.In(ToString, TEXT("InText")));
        auto* Trim = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Trim"), false);
        G.Link(G.Out(ToString), G.In(Trim, TEXT("SourceString")));
        auto* Short = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Left"), false);
        G.Link(G.Out(Trim), G.In(Short, TEXT("SourceString")));
        G.Lit(Short, TEXT("Count"), TEXT("16"));
        auto* Empty = G.Call(UKismetStringLibrary::StaticClass(), TEXT("IsEmpty"), false);
        G.Link(G.Out(Trim), G.In(Empty, TEXT("InString")));
        auto* Name = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectString"), false);
        G.Link(HexOf(G.Get(TEXT("PendingTint"))), G.In(Name, TEXT("A")));
        G.Link(G.Out(Short), G.In(Name, TEXT("B")));
        G.Link(G.Out(Empty), G.In(Name, TEXT("bPickA")));
        G.Set(TEXT("PendingName"), G.Out(Name));
        G.SetLit(TEXT("bPickingSlot"), TEXT("true"));
        SetLabel(G, TEXT("SaveSwatchText"), TEXT("CANCEL"));
        SetLabel(G, TEXT("PaletteStatus"), TEXT("Now click the swatch you want to replace."));
    }

    G.Mark(TEXT("widget: restore swatches"));
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("RestoreSwatches"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 30800);
        auto* Armed = G.Branch(G.Get(TEXT("bPaletteArmed")));
        G.Cur = G.ElseOut(Armed);
        G.SetLit(TEXT("bPaletteArmed"), TEXT("true"));
        SetLabel(G, TEXT("RestoreSwatchesText"), TEXT("CLICK TO CONFIRM"));
        SetLabel(G, TEXT("PaletteStatus"), TEXT("This replaces all 16 swatches with the originals."));
        G.Cur = G.ThenOut(Armed);
        for (int32 Index = 0; Index < NumSwatches; ++Index)
        {
            G.SetLit(SwatchTintVar(Index), FBlahajGraph::Color(SwatchTints[Index]));
            G.SetLit(SwatchNameVar(Index), SwatchNames[Index]);
        }
        G.SetLit(TEXT("bPaletteCustom"), TEXT("false"));
        G.SetLit(TEXT("bPaletteArmed"), TEXT("false"));
        G.SetLit(TEXT("bPickingSlot"), TEXT("false"));
        SetLabel(G, TEXT("SaveSwatchText"), TEXT("SAVE TO SWATCH"));
        SetLabel(G, TEXT("RestoreSwatchesText"), TEXT("RESTORE SWATCHES"));
        G.CallSelf(TEXT("RefreshSwatches"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("PaletteStatus"), TEXT("The original swatches are back."));
    }

    G.Mark(TEXT("widget: reset bag"));
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("ResetBag"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 32600);
        SetScalar(G, MPC, CurrentName(TEXT("Finish")), nullptr, TEXT("0.0"));
        SetVector(G, MPC, CurrentName(TEXT("Color")), G.Get(TEXT("CurrentDefault")));
        SetScalar(G, MPC, CurrentName(TEXT("Eyes")), nullptr, TEXT("0.0"));
        G.CallSelf(TEXT("Refresh"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("Status"), TEXT("This bag was reset to its default look."));
    }

    G.Mark(TEXT("widget: reset all"));
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("ResetAll"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 33000);
        auto* Armed = G.Branch(G.Get(TEXT("bResetArmed")));
        G.Cur = G.ElseOut(Armed);
        G.SetLit(TEXT("bResetArmed"), TEXT("true"));
        SetLabel(G, TEXT("ResetAllText"), TEXT("CLICK AGAIN TO CONFIRM"));
        G.Cur = G.ThenOut(Armed);
        for (int32 Index = 0; Index < NumBags; ++Index)
        {
            SetScalar(G, MPC, LiteralName(G, Keys[Index] + TEXT("Finish")), nullptr, TEXT("0.0"));
            SetVector(G, MPC, LiteralName(G, Keys[Index] + TEXT("Color")), nullptr, Defaults[Index]);
            SetScalar(G, MPC, LiteralName(G, Keys[Index] + TEXT("Eyes")), nullptr, TEXT("0.0"));
        }
        SetScalar(G, MPC, LiteralName(G, TEXT("HeartEyes")), nullptr, TEXT("0.0"));
        G.SetLit(TEXT("bResetArmed"), TEXT("false"));
        SetLabel(G, TEXT("ResetAllText"), TEXT("RESET ALL"));
        G.CallSelf(TEXT("Refresh"));
        G.CallSelf(TEXT("SaveSettings"));
        SetLabel(G, TEXT("Status"), TEXT("Every bag was reset. Your swatches and settings were kept."));
    }

    G.Mark(TEXT("widget: close"));
    {
        auto* Click = BoundEvent(G, Blueprint, TEXT("CloseButton"), UButton::StaticClass(), TEXT("OnClicked"));
        G.Begin(Click, 0, 34000);
        G.CallSelf(TEXT("CloseCustomizer"));

        G.Begin(CloseCustomizer, 0, 34300);
        auto* Destroy = G.Call(AActor::StaticClass(), TEXT("K2_DestroyActor"));
        G.Link(G.Get(TEXT("Stage")), G.In(Destroy, UEdGraphSchema_K2::PN_Self));
        auto* Restore = G.Branch(G.Get(TEXT("bRestoreGameInput")));
        G.Cur = G.ThenOut(Restore);
        auto* Owner2 = G.Call(UUserWidget::StaticClass(), TEXT("GetOwningPlayer"), false);
        auto* GameOnly = G.Call(UWidgetBlueprintLibrary::StaticClass(), TEXT("SetInputMode_GameOnly"));
        G.Link(G.Out(Owner2), G.In(GameOnly, TEXT("PlayerController")));
        G.SetOnLit(APlayerController::StaticClass(), TEXT("bShowMouseCursor"), G.Out(Owner2), TEXT("false"));
        auto* Remove = G.Call(UWidget::StaticClass(), TEXT("RemoveFromParent"));
        G.Link(G.ElseOut(Restore), G.ExecIn(Remove));
    }

    G.Mark(TEXT("widget: refresh swatches"));
    G.Begin(RefreshSwatches, 0, 35000);
    for (int32 Index = 0; Index < NumSwatches; ++Index)
    {
        auto* Paint = G.Call(UButton::StaticClass(), TEXT("SetBackgroundColor"));
        G.Link(WidgetRef(G, FString::Printf(TEXT("Swatch_%d"), Index)), G.In(Paint, UEdGraphSchema_K2::PN_Self));
        G.Link(Half(G.Get(SwatchTintVar(Index))), G.In(Paint, TEXT("InBackgroundColor")));
        SetTextTo(FString::Printf(TEXT("SwatchLabel_%d"), Index), ToText(G.Get(SwatchNameVar(Index))));
        auto* Tip = G.Call(UWidget::StaticClass(), TEXT("SetToolTipText"));
        G.Link(WidgetRef(G, FString::Printf(TEXT("Swatch_%d"), Index)), G.In(Tip, UEdGraphSchema_K2::PN_Self));
        G.Link(ToText(G.Get(SwatchNameVar(Index))), G.In(Tip, TEXT("InToolTipText")));
    }

    G.Mark(TEXT("widget: refresh"));
    // Refresh: highlight selections and sync every readout with the live values.
    G.Begin(Refresh, 0, 38000);
    {
        UEdGraphPin* Finish = RoundOf(GetScalar(G, MPC, CurrentName(TEXT("Finish"))));
        UEdGraphPin* Eyes = RoundOf(GetScalar(G, MPC, CurrentName(TEXT("Eyes"))));
        UEdGraphPin* Tint = GetVector(G, MPC, CurrentName(TEXT("Color")));
        for (int32 Index = 0; Index < NumFinishes; ++Index)
        {
            Highlight(FString::Printf(TEXT("Finish_%d"), Index), IntLiteral(G, Finish, Index, TEXT("EqualEqual_IntInt")));
        }
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Highlight(FString::Printf(TEXT("Eye_%d"), Index), IntLiteral(G, Eyes, Index, TEXT("EqualEqual_IntInt")));
        }
        SetTextTo(TEXT("FinishValue"), ToText(FinishName(Finish)));
        for (int32 Index = 0; Index < NumBags; ++Index)
        {
            // Read this bag's values first (the getters run in order), then paint its row.
            UEdGraphPin* BagFinish = RoundOf(GetScalar(G, MPC, LiteralName(G, Keys[Index] + TEXT("Finish"))));
            UEdGraphPin* BagTint = GetVector(G, MPC, LiteralName(G, Keys[Index] + TEXT("Color")));
            auto* Same = G.Call(UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"), false);
            G.Link(G.Get(TEXT("CurrentKey")), G.In(Same, TEXT("A")));
            G.Lit(Same, TEXT("B"), Keys[Index]);
            Highlight(FString::Printf(TEXT("Bag_%d"), Index), G.Out(Same));
            const FString Chip = FString::Printf(TEXT("BagChip_%d"), Index);
            auto* Texture = G.Call(UImage::StaticClass(), TEXT("SetBrushResourceObject"));
            G.Link(WidgetRef(G, Chip), G.In(Texture, UEdGraphSchema_K2::PN_Self));
            G.Link(ChipTexture(BagFinish), G.In(Texture, TEXT("ResourceObject")));
            auto* ChipColor = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), false);
            G.Link(Half(BagTint), G.In(ChipColor, TEXT("A")));
            G.Lit(ChipColor, TEXT("B"), TEXT("(R=1.0,G=1.0,B=1.0,A=1.0)"));
            G.Link(IntLiteral(G, BagFinish, 0, TEXT("EqualEqual_IntInt")), G.In(ChipColor, TEXT("bPickA")));
            auto* Paint = G.Call(UImage::StaticClass(), TEXT("SetColorAndOpacity"));
            G.Link(WidgetRef(G, Chip), G.In(Paint, UEdGraphSchema_K2::PN_Self));
            G.Link(G.Out(ChipColor), G.In(Paint, TEXT("InColorAndOpacity")));
            SetTextTo(FString::Printf(TEXT("BagSub_%d"), Index), ToText(FinishName(BagFinish)));
        }
        auto* Swatch = G.Call(UBorder::StaticClass(), TEXT("SetBrushColor"));
        G.Link(G.Get(TEXT("CurrentColor")), G.In(Swatch, UEdGraphSchema_K2::PN_Self));
        G.Link(Half(Tint), G.In(Swatch, TEXT("InBrushColor")));
        auto* HexText = G.Call(UEditableTextBox::StaticClass(), TEXT("SetText"));
        G.Link(G.Get(TEXT("HexInput")), G.In(HexText, UEdGraphSchema_K2::PN_Self));
        G.Link(ToText(HexOf(Tint)), G.In(HexText, TEXT("InText")));
    }

    G.Mark(TEXT("widget: save"));
    G.Begin(SaveSettings, 0, 46000);
    EmitSave(G, SaveClass, MPC, Keys, NumSwatches, true);
    SetLabel(G, TEXT("Status"), TEXT("All changes saved."));

    if (!Errors.IsEmpty() || !Compile(Blueprint, Errors, TEXT("logic")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return Blueprint->GeneratedClass;
}


// =====================================================================================
// Host Mod Actor
// =====================================================================================

UClass* UBlahajAuthoringLibrary::CreateCustomizerHost(UClass* WidgetClass, UClass* SaveClass,
    UMaterialParameterCollection* MPC, const TArray<FString>& Keys, FString& Error)
{
    UClass* Parent = LoadClass<AActor>(nullptr, TEXT("/PDML/Blueprints/ModActorBase.ModActorBase_C"));
    UClass* Settings = LoadClass<UObject>(nullptr, TEXT("/PDML/Blueprints/Settings/BPFL_PDML_Settings.BPFL_PDML_Settings_C"));
    if (!WidgetClass || !SaveClass || !MPC || !Parent || !Settings)
    {
        Error = TEXT("Missing widget, save class, MPC or PDML classes.");
        return nullptr;
    }
    if (Exists(HostPath))
    {
        Error = TEXT("BP_Blahaj already exists.");
        return nullptr;
    }
    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(HostPath),
        TEXT("BP_Blahaj"), BPTYPE_Normal);
    TArray<FString> Errors;
    AddVariable(Blueprint, TEXT("Customizer"), ObjectPin(WidgetClass));
    if (!Compile(Blueprint, Errors, TEXT("variables")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    FBlahajGraph G(Blueprint, Graph, Errors);

    auto ParentCall = [&](FName EventName)
    {
        UFunction* ParentFn = Parent->FindFunctionByName(EventName);
        if (ParentFn && ParentFn->GetOuterUClass() != AActor::StaticClass())
        {
            auto* Node = G.New<UK2Node_CallParentFunction>();
            Node->SetFromFunction(ParentFn);
            Node->AllocateDefaultPins();
            G.Step(Node);
            return Node;
        }
        return static_cast<UK2Node_CallParentFunction*>(nullptr);
    };

    auto Category = [&]() -> UEdGraphPin*
    {
        auto* Node = G.Call(Settings, TEXT("GetCategoryNameFromModName"));
        G.Lit(Node, TEXT("ModName"), TEXT("Blahaj"));
        return G.Out(Node, TEXT("CategoryName"));
    };

    G.Mark(TEXT("host: beginplay"));
    // ---- BeginPlay: apply the saved look, or migrate the old PDML values once. ----
    auto* Begin = G.Override(AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    G.Begin(Begin, 0, 0);
    ParentCall(TEXT("ReceiveBeginPlay"));
    auto* HasSave = G.Call(UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"));
    G.Lit(HasSave, TEXT("SlotName"), SlotName);
    G.Lit(HasSave, TEXT("UserIndex"), TEXT("0"));
    auto* Branch = G.Branch(G.Out(HasSave));

    G.Cur = G.ThenOut(Branch);
    G.Column(1400, 0);
    {
        auto* Load = G.Call(UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"));
        G.Lit(Load, TEXT("SlotName"), SlotName);
        G.Lit(Load, TEXT("UserIndex"), TEXT("0"));
        auto* AsSave = G.Cast(SaveClass, G.Out(Load));
        UEdGraphPin* Save = AsSave->GetCastResultPin();
        for (const FString& Key : Keys)
        {
            SetScalar(G, MPC, LiteralName(G, Key + TEXT("Finish")), G.GetFrom(SaveClass, FName(Key + TEXT("Finish")), Save));
            SetVector(G, MPC, LiteralName(G, Key + TEXT("Color")), G.GetFrom(SaveClass, FName(Key + TEXT("Color")), Save));
        }
        SetScalar(G, MPC, LiteralName(G, TEXT("HeartEyes")), G.GetFrom(SaveClass, TEXT("HeartEyes"), Save));
        // Per-bag eyes. An older save's global Heart Eyes turns hearts on for every bag.
        for (const FString& Key : Keys)
        {
            auto* Max = G.Call(UKismetMathLibrary::StaticClass(), TEXT("FMax"), false);
            G.Link(G.GetFrom(SaveClass, FName(Key + TEXT("Eyes")), Save), G.In(Max, TEXT("A")));
            G.Link(G.GetFrom(SaveClass, TEXT("HeartEyes"), Save), G.In(Max, TEXT("B")));
            SetScalar(G, MPC, LiteralName(G, Key + TEXT("Eyes")), G.Out(Max));
        }
    }

    G.Cur = G.ElseOut(Branch);
    G.Column(1400, 1600);
    {
        UFunction* GetChoice = Settings->FindFunctionByName(TEXT("GetChoiceSettingValue"));
        UFunction* GetColor = Settings->FindFunctionByName(TEXT("GetColorSettingValue"));
        UEdGraphPin* Cat = Category();
        auto Migrate = [&](FName Getter, const FString& Id, bool bColor, const FString& Parameter)
        {
            auto* Get = G.Call(Settings, Getter);
            G.Link(Cat, G.In(Get, TEXT("ConfigName")));
            G.Lit(Get, TEXT("UniqueName"), Id);
            auto* Found = G.Branch(G.Out(Get, TEXT("Successful")));
            G.Cur = G.ThenOut(Found);
            if (bColor)
                SetVector(G, MPC, LiteralName(G, Parameter), G.Out(Get, TEXT("Value")));
            else
                SetScalar(G, MPC, LiteralName(G, Parameter), G.Out(Get, TEXT("Value")));
            UEdGraphPin* Done = G.Cur;
            // Rejoin: both outcomes continue at the next node in the chain.
            auto* Join = G.New<UK2Node_ExecutionSequence>();
            Join->AllocateDefaultPins();
            G.Link(Done, G.ExecIn(Join));
            G.Link(G.ElseOut(Found), G.ExecIn(Join));
            G.Cur = Join->GetThenPinGivenIndex(0);
        };
        if (GetChoice && GetColor)
        {
            for (const FString& Key : Keys)
            {
                Migrate(TEXT("GetChoiceSettingValue"), TEXT("Blahaj") + Key + TEXT("DetailFinish"), false, Key + TEXT("Finish"));
                Migrate(TEXT("GetColorSettingValue"), TEXT("Blahaj") + Key + TEXT("Color"), true, Key + TEXT("Color"));
            }
            Migrate(TEXT("GetChoiceSettingValue"), TEXT("BlahajHeartEyes"), false, TEXT("HeartEyes"));
        }
        EmitSave(G, SaveClass, MPC, Keys);
    }

    G.Mark(TEXT("host: tick"));
    // ---- Tick: open/close on the PDML key (works while paused). ----
    auto* Tick = G.Override(AActor::StaticClass(), TEXT("ReceiveTick"));
    G.Begin(Tick, 0, 4200);
    ParentCall(TEXT("ReceiveTick"));
    auto* GetPC = G.Call(UGameplayStatics::StaticClass(), TEXT("GetPlayerController"), false);
    G.Lit(GetPC, TEXT("PlayerIndex"), TEXT("0"));
    UEdGraphPin* PC = G.Out(GetPC);

    UEdGraphPin* KeyPin = nullptr;
    if (UFunction* GetKeybind = Settings->FindFunctionByName(TEXT("GetKeybindSettingValue")))
    {
        auto* Get = G.Call(Settings, TEXT("GetKeybindSettingValue"));
        if (UEdGraphPin* Config = Get->FindPin(TEXT("ConfigName"), EGPD_Input))
            G.Link(Category(), Config);
        if (Get->FindPin(TEXT("UniqueName"), EGPD_Input))
            G.Lit(Get, TEXT("UniqueName"), KeybindId);
        for (UEdGraphPin* P : Get->Pins)
        {
            if (P->Direction != EGPD_Output || P->PinType.PinCategory != UEdGraphSchema_K2::PC_Struct)
                continue;
            if (P->PinType.PinSubCategoryObject == FInputChord::StaticStruct())
            {
                auto* Break = G.New<UK2Node_BreakStruct>();
                Break->StructType = FInputChord::StaticStruct();
                Break->AllocateDefaultPins();
                G.Link(P, Break->FindPin(FInputChord::StaticStruct()->GetFName(), EGPD_Input));
                KeyPin = Break->FindPin(TEXT("Key"), EGPD_Output);
                break;
            }
            if (P->PinType.PinSubCategoryObject == FKey::StaticStruct())
            {
                KeyPin = P;
                break;
            }
        }
    }
    auto* Pressed = G.Call(APlayerController::StaticClass(), TEXT("WasInputKeyJustPressed"));
    G.Link(PC, G.In(Pressed, UEdGraphSchema_K2::PN_Self));
    if (KeyPin)
    {
        G.Link(KeyPin, G.In(Pressed, TEXT("Key")));
    }
    else
    {
        G.Lit(Pressed, TEXT("Key"), TEXT("F6"));
        UE_LOG(LogTemp, Warning, TEXT("Blahaj: PDML keybind output not found; using a fixed F6 key."));
    }
    auto* WasPressed = G.Branch(G.Out(Pressed));
    G.Cur = G.ThenOut(WasPressed);
    auto* Valid = G.Call(UKismetSystemLibrary::StaticClass(), TEXT("IsValid"), false);
    G.Link(G.Get(TEXT("Customizer")), G.In(Valid, TEXT("Object")));
    auto* HasWidget = G.Branch(G.Out(Valid));
    G.Cur = G.ThenOut(HasWidget);
    auto* InViewport = G.Call(UUserWidget::StaticClass(), TEXT("IsInViewport"), false);
    G.Link(G.Get(TEXT("Customizer")), G.In(InViewport, UEdGraphSchema_K2::PN_Self));
    auto* IsOpen = G.Branch(G.Out(InViewport));
    G.Cur = G.ThenOut(IsOpen);
    auto* Close = G.Call(WidgetClass, TEXT("CloseCustomizer"));
    G.Link(G.Get(TEXT("Customizer")), G.In(Close, UEdGraphSchema_K2::PN_Self));

    // Create the widget through the same library call the CreateWidget node expands into.
    auto* Create = G.New<UK2Node_CallFunction>();
    Create->SetFromFunction(UWidgetBlueprintLibrary::StaticClass()->FindFunctionByName(TEXT("Create")));
    Create->AllocateDefaultPins();
    G.Context(Create);
    G.LitObj(Create, TEXT("WidgetType"), WidgetClass);
    G.Link(PC, G.In(Create, TEXT("OwningPlayer")));
    G.Link(G.ElseOut(HasWidget), G.ExecIn(Create));
    G.Link(G.ElseOut(IsOpen), G.ExecIn(Create));
    G.Cur = G.ThenOut(Create);
    auto* AsWidget = G.Cast(WidgetClass, G.Out(Create));
    G.Set(TEXT("Customizer"), AsWidget->GetCastResultPin());
    auto* Add = G.Call(UUserWidget::StaticClass(), TEXT("AddToViewport"));
    G.Link(G.Get(TEXT("Customizer")), G.In(Add, UEdGraphSchema_K2::PN_Self));
    G.Lit(Add, TEXT("ZOrder"), TEXT("1000"));

    if (!Errors.IsEmpty() || !Compile(Blueprint, Errors, TEXT("graph")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    AActor* Defaults = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
    Defaults->PrimaryActorTick.bCanEverTick = true;
    Defaults->PrimaryActorTick.bStartWithTickEnabled = true;
    Defaults->PrimaryActorTick.bTickEvenWhenPaused = true;
    Defaults->PrimaryActorTick.TickInterval = 0.0f;
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return Blueprint->GeneratedClass;
}

// =====================================================================================
// 1.5 Settings host: applies the PDML settings page to the bag materials (no custom menu).
// Built the way you would by hand: UpdateEveryBag calls one shared ApplyBag event once per bag.
// =====================================================================================

UClass* UBlahajAuthoringLibrary::CreateSettingsHost(UMaterialParameterCollection* MPC, const TArray<FString>& Keys,
    const TArray<FLinearColor>& Defaults, const TArray<FLinearColor>& PresetTints, FString& Error)
{
    UClass* Parent = LoadClass<AActor>(nullptr, TEXT("/PDML/Blueprints/ModActorBase.ModActorBase_C"));
    UClass* Settings = LoadClass<UObject>(nullptr, TEXT("/PDML/Blueprints/Settings/BPFL_PDML_Settings.BPFL_PDML_Settings_C"));
    if (!MPC || !Parent || !Settings || Keys.IsEmpty() || Defaults.Num() != Keys.Num() || PresetTints.IsEmpty())
    {
        Error = TEXT("Missing MPC, PDML classes or bag data.");
        return nullptr;
    }
    if (Exists(HostPath))
    {
        Error = TEXT("BP_Blahaj already exists.");
        return nullptr;
    }
    UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(HostPath),
        TEXT("BP_Blahaj"), BPTYPE_Normal);
    TArray<FString> Errors;

    // PresetColors: the 16 named plush colors, editable in Class Defaults.
    FEdGraphPinType ColorArray = ColorPin();
    ColorArray.ContainerType = EPinContainerType::Array;
    FString PresetDefault = TEXT("(");
    for (int32 Index = 0; Index < PresetTints.Num(); ++Index)
    {
        PresetDefault += (Index ? TEXT(",") : TEXT("")) + FBlahajGraph::Color(PresetTints[Index]);
    }
    PresetDefault += TEXT(")");
    AddVariable(Blueprint, TEXT("PresetColors"), ColorArray, PresetDefault);

    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
    FBlahajGraph G(Blueprint, Graph, Errors);
    auto* UpdateEveryBag = G.Custom(TEXT("UpdateEveryBag"));
    auto* ApplyBag = G.Custom(TEXT("ApplyBag"), { { TEXT("Key"), StringPin() }, { TEXT("DefaultColor"), ColorPin() } });
    if (!Compile(Blueprint, Errors, TEXT("events")))
    {
        Error = Joined(Errors);
        return nullptr;
    }

    auto ParentCall = [&](FName EventName)
    {
        UFunction* ParentFn = Parent->FindFunctionByName(EventName);
        if (ParentFn && ParentFn->GetOuterUClass() != AActor::StaticClass())
        {
            auto* Node = G.New<UK2Node_CallParentFunction>();
            Node->SetFromFunction(ParentFn);
            Node->AllocateDefaultPins();
            G.Step(Node);
        }
    };

    // BeginPlay and a slow Tick (0.25 s) both run UpdateEveryBag.
    auto* Begin = G.Override(AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    G.Begin(Begin, 0, 0);
    ParentCall(TEXT("ReceiveBeginPlay"));
    G.CallSelf(TEXT("UpdateEveryBag"));
    auto* Tick = G.Override(AActor::StaticClass(), TEXT("ReceiveTick"));
    G.Begin(Tick, 0, 300);
    ParentCall(TEXT("ReceiveTick"));
    G.CallSelf(TEXT("UpdateEveryBag"));

    // UpdateEveryBag: ApplyBag once per bag type.
    G.Begin(UpdateEveryBag, 0, 700);
    for (int32 Bag = 0; Bag < Keys.Num(); ++Bag)
    {
        auto* Call = G.CallSelf(TEXT("ApplyBag"));
        G.Lit(Call, TEXT("Key"), Keys[Bag]);
        G.Lit(Call, TEXT("DefaultColor"), FBlahajGraph::Color(Defaults[Bag]));
    }

    // ApplyBag(Key, DefaultColor)
    G.Mark(TEXT("host: ApplyBag"));
    G.Begin(ApplyBag, 0, 1200);
    UEdGraphPin* Key = G.Out(ApplyBag, TEXT("Key"));
    auto* CategoryNode = G.Call(Settings, TEXT("GetCategoryNameFromModName"));
    G.Lit(CategoryNode, TEXT("ModName"), TEXT("Blahaj"));
    UEdGraphPin* Category = G.Out(CategoryNode, TEXT("CategoryName"));
    // Setting IDs are "Blahaj" + Key + suffix, e.g. BlahajStandardFinish.
    auto* IdBase = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), false);
    G.Lit(IdBase, TEXT("A"), TEXT("Blahaj"));
    G.Link(Key, G.In(IdBase, TEXT("B")));
    auto Getter = [&](const TCHAR* Function, const TCHAR* Suffix) -> UEdGraphPin*
    {
        auto* Get = G.Call(Settings, Function);
        G.Link(Category, G.In(Get, TEXT("ConfigName")));
        auto* Id = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"), false);
        G.Link(G.Out(IdBase), G.In(Id, TEXT("A")));
        G.Lit(Id, TEXT("B"), Suffix);
        UEdGraphPin* Unique = G.In(Get, TEXT("UniqueName"));
        if (Unique && Unique->PinType.PinCategory == UEdGraphSchema_K2::PC_Name)
        {
            auto* AsName = G.Call(UKismetStringLibrary::StaticClass(), TEXT("Conv_StringToName"), false);
            G.Link(G.Out(Id), G.In(AsName, TEXT("InString")));
            G.Link(G.Out(AsName), Unique);
        }
        else
        {
            G.Link(G.Out(Id), Unique);
        }
        return G.Out(Get, TEXT("Value"));
    };
    auto AsIndex = [&](UEdGraphPin* Value) -> UEdGraphPin*
    {
        if (Value && Value->PinType.PinCategory == UEdGraphSchema_K2::PC_Int)
        {
            return Value;
        }
        auto* Round = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Round"), false);
        G.Link(Value, G.In(Round, TEXT("A")));
        return G.Out(Round);
    };

    // Read the four settings (the getters run in this order), then write the material parameters.
    UEdGraphPin* Finish = Getter(TEXT("GetChoiceSettingValue"), TEXT("Finish"));
    UEdGraphPin* Eyes = Getter(TEXT("GetChoiceSettingValue"), TEXT("Eyes"));
    UEdGraphPin* Preset = AsIndex(Getter(TEXT("GetChoiceSettingValue"), TEXT("ColorPreset")));
    UEdGraphPin* Custom = Getter(TEXT("GetColorSettingValue"), TEXT("CustomColor"));
    SetScalar(G, MPC, DynamicName(G, Key, TEXT("Finish")), Finish);
    SetScalar(G, MPC, DynamicName(G, Key, TEXT("Eyes")), Eyes);

    // Plush Color: 0 = Bag Default, 1..16 = PresetColors, 17 = Custom Color.
    auto* Shift = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Subtract_IntInt"), false);
    G.Link(Preset, G.In(Shift, TEXT("A")));
    G.Lit(Shift, TEXT("B"), TEXT("1"));
    auto* Clamp = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Clamp"), false);
    G.Link(G.Out(Shift), G.In(Clamp, TEXT("Value")));
    G.Lit(Clamp, TEXT("Min"), TEXT("0"));
    G.Lit(Clamp, TEXT("Max"), FString::FromInt(PresetTints.Num() - 1));
    auto* Item = G.New<UK2Node_GetArrayItem>();
    Item->AllocateDefaultPins();
    G.Link(G.Get(TEXT("PresetColors")), Item->GetTargetArrayPin());
    G.Link(G.Out(Clamp), Item->GetIndexPin());
    auto* PickDefault = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), false);
    G.Link(G.Out(ApplyBag, TEXT("DefaultColor")), G.In(PickDefault, TEXT("A")));
    G.Link(Item->GetResultPin(), G.In(PickDefault, TEXT("B")));
    G.Link(IntLiteral(G, Preset, 0, TEXT("EqualEqual_IntInt")), G.In(PickDefault, TEXT("bPickA")));
    // PDML colors are plain linear colors; the plush tint scale is 2x.
    auto* Double = G.Call(UKismetMathLibrary::StaticClass(), TEXT("Multiply_LinearColorLinearColor"), false);
    G.Link(Custom, G.In(Double, TEXT("A")));
    G.Lit(Double, TEXT("B"), TEXT("(R=2.0,G=2.0,B=2.0,A=1.0)"));
    auto* PickCustom = G.Call(UKismetMathLibrary::StaticClass(), TEXT("SelectColor"), false);
    G.Link(G.Out(Double), G.In(PickCustom, TEXT("A")));
    G.Link(G.Out(PickDefault), G.In(PickCustom, TEXT("B")));
    G.Link(IntLiteral(G, Preset, PresetTints.Num() + 1, TEXT("EqualEqual_IntInt")), G.In(PickCustom, TEXT("bPickA")));
    SetVector(G, MPC, DynamicName(G, Key, TEXT("Color")), G.Out(PickCustom));

    // Delete unused gray starter events (ActorBeginOverlap).
    for (int32 Index = Graph->Nodes.Num() - 1; Index >= 0; --Index)
    {
        auto* Event = Cast<UK2Node_Event>(Graph->Nodes[Index]);
        if (Event && !Event->IsNodeEnabled())
        {
            bool bUsed = false;
            for (UEdGraphPin* Pin : Event->Pins)
                bUsed |= Pin->LinkedTo.Num() > 0;
            if (!bUsed)
                FBlueprintEditorUtils::RemoveNode(Blueprint, Event, true);
        }
    }
    if (!Errors.IsEmpty() || !Compile(Blueprint, Errors, TEXT("graph")))
    {
        Error = Joined(Errors);
        return nullptr;
    }
    AActor* ActorDefaults = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
    ActorDefaults->PrimaryActorTick.bCanEverTick = true;
    ActorDefaults->PrimaryActorTick.bStartWithTickEnabled = true;
    ActorDefaults->PrimaryActorTick.bTickEvenWhenPaused = true;
    ActorDefaults->PrimaryActorTick.TickInterval = 0.25f;
    FAssetRegistryModule::AssetCreated(Blueprint);
    Blueprint->MarkPackageDirty();
    return Blueprint->GeneratedClass;
}
