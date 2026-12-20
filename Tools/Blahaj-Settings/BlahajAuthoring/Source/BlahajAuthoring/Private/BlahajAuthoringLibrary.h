#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "BlahajAuthoringLibrary.generated.h"

class UMaterial;
class UMaterialInterface;
class UMaterialParameterCollection;
class USkeletalMesh;
class UStaticMesh;
class UTexture;
class UTexture2D;
class UTextureRenderTarget2D;

UCLASS()
class UBlahajAuthoringLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // ---- Earlier authoring tools (kept for reference builds) ----
    UFUNCTION(BlueprintCallable)
    static UMaterialParameterCollection* CreateFinishCollection(const TArray<FString>& Keys, const TArray<FLinearColor>& Tints);

    UFUNCTION(BlueprintCallable)
    static FString SetWorldBagSize(USkeletalMesh* Mesh, bool bLarger);

    UFUNCTION(BlueprintCallable)
    static FString CreateFinishActor(UMaterialParameterCollection* Collection, const FString& ModName,
        const TArray<FString>& Keys, const TArray<FLinearColor>& Tints);

    UFUNCTION(BlueprintCallable)
    static FString RegisterFinishSettings(UObject* Metadata, UClass* ActorClass, const TArray<FString>& Keys,
        const TArray<FString>& Labels, const TArray<FLinearColor>& Tints);

    // ---- Blahaj Customizer (1.3.0) ----

    // Rewrites the finish shader snippets: Kawaii and Celeste prints in slots 12 and 13, clean heart eyes.
    UFUNCTION(BlueprintCallable)
    static FString UpgradeFinishMaterial(UMaterial* Material, UTexture* FabricTexture,
        UTexture* KawaiiTexture, UTexture* CelesteTexture, const FString& Key);

    // 1.5: per-bag Finish / Plush Color / Custom Hex / Eyes rows on PDML's own settings page.
    UFUNCTION(BlueprintCallable)
    static FString RegisterSimpleSettings(UObject* Metadata, UClass* ActorClass, const TArray<FString>& Keys,
        const TArray<FString>& Labels, const TArray<FString>& FinishNames, const TArray<FString>& ColorNames,
        const TArray<FLinearColor>& CustomDefaults);

    // 1.5: Mod Actor that applies those settings to the bag material parameters.
    UFUNCTION(BlueprintCallable)
    static UClass* CreateSettingsHost(UMaterialParameterCollection* Collection, const TArray<FString>& Keys,
        const TArray<FLinearColor>& Defaults, const TArray<FLinearColor>& PresetTints, FString& Error);

    // Adds any missing scalar parameters (default 0) to a parameter collection.
    UFUNCTION(BlueprintCallable)
    static FString EnsureCollectionScalars(UMaterialParameterCollection* Collection, const TArray<FString>& Names);

    // SaveGame class that stores every bag's finish and color, Heart Eyes and the swatch palette.
    UFUNCTION(BlueprintCallable)
    static UClass* CreateCustomizerSave(const TArray<FString>& Keys, int32 NumSwatches, FString& Error);

    // Off-screen turntable that renders the shark into the preview render target.
    UFUNCTION(BlueprintCallable)
    static UClass* CreatePreviewStage(UStaticMesh* Mesh, UTextureRenderTarget2D* Target, FString& Error);

    // The Customizer screen itself.
    UFUNCTION(BlueprintCallable)
    static UClass* CreateCustomizerWidget(UClass* SaveClass, UClass* StageClass,
        UMaterialParameterCollection* Collection, UTextureRenderTarget2D* Target,
        const TArray<UTexture2D*>& Thumbnails, const TArray<UTexture2D*>& Chips, const TArray<UTexture2D*>& Icons,
        const TArray<FString>& FinishNames, const TArray<FString>& Keys, const TArray<FString>& Labels, const TArray<FLinearColor>& Defaults,
        const TArray<UMaterialInterface*>& Materials, const TArray<FLinearColor>& SwatchTints,
        const TArray<FLinearColor>& SwatchDisplay, const TArray<FString>& SwatchNames, FString& Error);

    // PDML Mod Actor: loads saved looks, migrates old PDML values once, opens the Customizer on its key.
    UFUNCTION(BlueprintCallable)
    static UClass* CreateCustomizerHost(UClass* WidgetClass, UClass* SaveClass,
        UMaterialParameterCollection* Collection, const TArray<FString>& Keys, FString& Error);

    // Replaces Blahaj's PDML settings page with one keybind row and registers the new Mod Actor.
    UFUNCTION(BlueprintCallable)
    static FString RegisterCustomizerSettings(UObject* Metadata, UClass* ActorClass);
};
