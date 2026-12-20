#include "BlahajAuthoringLibrary.h"

#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SkinnedAssetCompiler.h"
#include "StaticMeshAttributes.h"

FString UBlahajAuthoringLibrary::SetWorldBagSize(USkeletalMesh* Mesh, bool bLarger)
{
    if (!Mesh || Mesh->GetOutermost()->GetName() !=
        TEXT("/Game/Gameplay/Player/Props/Moneybag_01/Meshes/SK_MoneyBag_01_World_PD3"))
    {
        return TEXT("Expected the dropped bag replacement mesh.");
    }
    constexpr double Larger = 1.15;
    const FVector DefaultDimensions(42.455, 83.764, 38.963);
    const double TargetScale = bLarger ? Larger : 1.0;
    const FBoxSphereBounds Current = Mesh->GetImportedBounds();
    const FVector Dimensions = Current.BoxExtent * 2.0;
    const double CurrentScale = Dimensions.Equals(DefaultDimensions, 0.20) ? 1.0 :
        (Dimensions.Equals(DefaultDimensions * Larger, 0.20) ? Larger : 0.0);
    if (CurrentScale == 0.0 || Mesh->GetLODNum() == 0)
    {
        return TEXT("The dropped bag dimensions do not match either supported size.");
    }
    if (CurrentScale == TargetScale)
    {
        return FString();
    }

    TArray<FMeshDescription*> Descriptions;
    for (int32 Lod = 0; Lod < Mesh->GetLODNum(); ++Lod)
    {
        FMeshDescription* Description = Mesh->GetMeshDescription(Lod);
        if (!Description || Description->Vertices().Num() == 0)
        {
            return TEXT("The dropped bag is missing editable vertex positions.");
        }
        Descriptions.Add(Description);
    }
    const FVector Pivot(Current.Origin.X, Current.Origin.Y, Current.Origin.Z - Current.BoxExtent.Z);
    const double Factor = TargetScale / CurrentScale;
    Mesh->Modify();
    for (int32 Lod = 0; Lod < Descriptions.Num(); ++Lod)
    {
        FMeshDescription& Description = *Descriptions[Lod];
        auto Positions = FStaticMeshAttributes(Description).GetVertexPositions();
        for (const FVertexID Vertex : Description.Vertices().GetElementIDs())
        {
            Positions[Vertex] = FVector3f(Pivot + (FVector(Positions[Vertex]) - Pivot) * Factor);
        }
        if (!Mesh->CommitMeshDescription(Lod))
        {
            return TEXT("Could not save the dropped bag geometry.");
        }
    }
    Mesh->SetImportedBounds(FBoxSphereBounds(
        Pivot + (Current.Origin - Pivot) * Factor, Current.BoxExtent * Factor, Current.SphereRadius * Factor));
    Mesh->Build();
    USkinnedAsset* Pending[] = {Mesh};
    FSkinnedAssetCompilingManager::Get().FinishCompilation(Pending);
    const FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering();
    if (!RenderData || RenderData->LODRenderData.IsEmpty())
    {
        return TEXT("The dropped bag render mesh did not rebuild.");
    }
    const auto& Positions = RenderData->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
    FBox RenderBounds(ForceInit);
    for (uint32 Vertex = 0; Vertex < Positions.GetNumVertices(); ++Vertex)
    {
        RenderBounds += FVector(Positions.VertexPosition(Vertex));
    }
    if (!RenderBounds.IsValid || !RenderBounds.GetSize().Equals(DefaultDimensions * TargetScale, 0.25)
        || !FMath::IsNearlyEqual(RenderBounds.Min.Z, Pivot.Z, 0.25))
    {
        return TEXT("The rebuilt render geometry did not match the selected size and ground height.");
    }
    Mesh->MarkPackageDirty();
    return FString();
}
