#include "BlahajAuthoringLibrary.h"

#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialParameterCollection.h"
#include "Engine/Texture.h"

namespace
{
// 1.3: the heart fully covers the printed eye, so the fabric is used untouched (the old
// eye "cleanup" painted a light disc around the heart).
const TCHAR* BaseHead = TEXT("float3 original = Fabric.rgb;\n");

const TCHAR* BaseBody = TEXT(R"HLSL(
float gray = dot(original, float3(0.30, 0.59, 0.11));
int selected = (int)round(Finish);
if (selected <= 0) return lerp(original, gray * Tint.rgb, saturate((original.b - original.r) * 12.0));

float3 camo;
float2 tile = UV * 1.4;
float lo = 0.40;
float hi = 1.40;
if (selected >= 12)
{
    // Printed fabrics. The two flanks are mirrored in UV space, so flip the upper one to keep
    // the prints upright on both sides, and keep the fabric shading gentle so no dark streaks show.
    float2 printUV = float2(UV.x, UV.y < 0.6225 ? 1.245 - UV.y : UV.y);
    if (selected == 12)
        camo = Texture2DSample(Kawaii, KawaiiSampler, printUV * 5.0).rgb;
    else
        camo = Texture2DSample(Celeste, CelesteSampler, printUV * 3.0).rgb;
    lo = 0.82;
    hi = 1.10;
}
else if (selected == 2)
    camo = Texture2DSample(BlueWoodland, BlueWoodlandSampler, tile).rgb;
else if (selected == 5)
{
    float2 region = 1.0 - abs(frac(tile * 0.5) * 2.0 - 1.0);
    camo = Texture2DSample(RedTiger, RedTigerSampler, lerp(0.089, 0.911, region)).rgb;
}
else if (selected == 6)
    camo = Texture2DSample(BlueTiger, BlueTigerSampler, tile).rgb;
else if (selected == 7)
    camo = Texture2DSample(Spectrum, SpectrumSampler, UV).rgb;
else if (selected == 8)
    camo = Texture2DSample(BluntForce, BluntForceSampler, tile).rgb;
else if (selected == 9)
    camo = Texture2DSample(Camo1987, Camo1987Sampler, UV).rgb;
else if (selected == 10)
    camo = Texture2DSample(Damascus, DamascusSampler, UV).rgb;
else if (selected == 11)
    camo = Texture2DSample(Oceanic, OceanicSampler, UV).rgb;
else
{
    bool arctic = selected == 4;
    bool digital = selected == 3 || selected == 4;
    float3 green = arctic ? float3(0.53, 0.61, 0.66) : float3(0.11, 0.16, 0.048);
    float3 tan = arctic ? float3(0.78, 0.82, 0.82) : float3(0.22, 0.16, 0.085);
    float3 dark = arctic ? float3(0.115, 0.15, 0.19) : float3(0.029, 0.042, 0.021);
    float2 uv = digital ? (floor(UV * 120.0) + 0.5) / 120.0 : UV;
    float2 p = uv * (digital ? 41.0 : 17.0);
    float2 w = sin(p.yx * float2(1.51, 2.13) + sin(p.xy * 0.88));
    float patch = sin(p.x + w.x * 1.74) + sin(p.y * 0.87 + w.y * 1.65);
    camo = lerp(green, tan, smoothstep(-0.14, -0.03, patch));
    camo = lerp(camo, dark, smoothstep(0.75, 0.88, patch));
}
return lerp(original, camo * lerp(lo, hi, saturate(gray * 2.05)), FabricMask);
)HLSL");

// Eye overlay. Enabled is the bag's <Key>Eyes value: 0 none, 1 heart, 2 starry.
// The output is the fill mask, plus 1 where the starry highlight sits (EyeColor splits them).
const TCHAR* EyeCode = TEXT(R"HLSL(
if (Enabled < 0.5) return 0.0;
bool upperIsland = UV.y < 0.62;
float2 center = upperIsland ? float2(0.154, 0.491) : float2(0.146, 0.754);
float2 p = (UV - center) / float2(0.021, 0.018);
p.y *= upperIsland ? -1.0 : 1.0;
if (any(abs(p) > 1.8)) return 0.0;
if (Enabled < 1.5)
{
    float q = dot(p, p) - 1.0;
    float edge = q * q * q + p.x * p.x * p.y * p.y * p.y;
    // Screen-space anti-aliasing keeps the outline crisp at any distance.
    float w = max(fwidth(edge) * 0.75, 0.002);
    return 1.0 - smoothstep(-w, w, edge);
}
// Starry eyes: a soft rounded five-point star, big enough to cover the printed eye.
const float2 k1 = float2(0.809016994, -0.587785252);
const float2 k2 = float2(-k1.x, k1.y);
float2 t = float2(abs(p.x), -p.y);
t -= 2.0 * max(dot(k1, t), 0.0) * k1;
t -= 2.0 * max(dot(k2, t), 0.0) * k2;
t.x = abs(t.x);
t.y -= 1.35;
float2 ba = 0.55 * float2(-k1.y, k1.x) - float2(0.0, 1.0);
float h = clamp(dot(t, ba) / dot(ba, ba), 0.0, 1.35);
float d = length(t - ba * h) * sign(t.y * ba.x - t.x * ba.y) - 0.08;
float w = max(fwidth(d) * 0.75, 0.002);
float fill = 1.0 - smoothstep(-w, w, d);
float2 hp = float2(p.x, -p.y) - float2(-0.30, 0.30);
float shine = 1.0 - smoothstep(0.17 - w, 0.17 + w, length(hp));
return fill + shine * fill;
)HLSL");

// Base color with the eye overlay: red heart, or a gold star with a little white shine.
const TCHAR* EyeColorCode = TEXT(R"HLSL(
float fill = saturate(Eye);
float shine = saturate(Eye - 1.0);
float3 eyeColor = Style > 1.5 ? float3(0.947, 0.515, 0.027) : float3(0.56, 0.007, 0.019);
return lerp(lerp(FinishColor.rgb, eyeColor, fill), float3(1.0, 1.0, 1.0), shine * 0.9);
)HLSL");

// Gold and Chrome were replaced by Kawaii and Celeste in 1.3, so nothing is metallic any more.
// The marker comment lets later runs find this node again.
const TCHAR* MetalCode = TEXT("// blahaj-metal (Finish < 11.5 metals retired)\nreturn 0.0;");

const TCHAR* RoughCode = TEXT("return lerp(0.84, 0.84, Metal);");

const TCHAR* SheenCode = TEXT(R"HLSL(
if (Metal <= 0.001) return float3(0, 0, 0);
// A soft studio environment so the metals read as polished even in dim heists.
float3 r = normalize(Reflection);
float ndv = saturate(dot(normalize(Normal), normalize(View)));
float sky = smoothstep(-0.25, 0.85, r.z);
float box1 = pow(saturate(dot(r, normalize(float3(0.55, -0.45, 0.70)))), 22.0);
float box2 = pow(saturate(dot(r, normalize(float3(-0.70, 0.50, 0.45)))), 36.0);
float horizon = exp(-abs(r.z) * 6.0);
float3 env = 0.08 + 0.30 * sky + 0.95 * box1 + 0.60 * box2 + 0.22 * horizon;
bool gold = Finish >= 12.5;
float3 f0 = gold ? float3(1.0, 0.71, 0.29) : float3(0.96, 0.96, 0.97);
float3 fresnel = f0 + (1.0 - f0) * pow(1.0 - ndv, 5.0);
return env * fresnel * Metal * (gold ? 0.5 : 0.6);
)HLSL");

const TCHAR* NormalCode = TEXT("return normalize(lerp(Detail.rgb, float3(0, 0, 1), Metal * 0.9));");

FCustomInput* FindInput(UMaterialExpressionCustom* Custom, FName Name)
{
    for (FCustomInput& Input : Custom->Inputs)
    {
        if (Input.InputName == Name)
        {
            return &Input;
        }
    }
    return nullptr;
}

void SetInput(UMaterialExpressionCustom* Custom, FName Name, UMaterialExpression* Source)
{
    FCustomInput* Input = FindInput(Custom, Name);
    if (!Input)
    {
        FCustomInput Added;
        Added.InputName = Name;
        Custom->Inputs.Add(Added);
        Input = &Custom->Inputs.Last();
    }
    Input->Input.Connect(0, Source);
}

UMaterialExpression* SourceOf(UMaterialExpressionCustom* Custom, FName Name)
{
    FCustomInput* Input = Custom ? FindInput(Custom, Name) : nullptr;
    if (!Input)
    {
        return nullptr;
    }
    UMaterialExpression* Source = Input->Input.Expression;
    return Source;
}
}

FString UBlahajAuthoringLibrary::EnsureCollectionScalars(UMaterialParameterCollection* Collection,
    const TArray<FString>& Names)
{
    if (!Collection)
    {
        return TEXT("Missing parameter collection.");
    }
    bool bChanged = false;
    for (const FString& Name : Names)
    {
        if (Collection->GetScalarParameterByName(FName(*Name)))
        {
            continue;
        }
        if (!bChanged)
        {
            Collection->PreEditChange(nullptr);
            bChanged = true;
        }
        FCollectionScalarParameter& Added = Collection->ScalarParameters.AddDefaulted_GetRef();
        Added.ParameterName = FName(*Name);
        Added.DefaultValue = 0.0f;
    }
    if (bChanged)
    {
        Collection->PostEditChange();
        Collection->MarkPackageDirty();
    }
    return FString();
}

FString UBlahajAuthoringLibrary::UpgradeFinishMaterial(UMaterial* Material, UTexture* FabricTexture,
    UTexture* KawaiiTexture, UTexture* CelesteTexture, const FString& Key)
{
    if (!Material || !FabricTexture || !KawaiiTexture || !CelesteTexture)
    {
        return TEXT("Missing material or texture.");
    }
    UMaterialExpressionCustom *Base = nullptr, *Eye = nullptr, *Metal = nullptr, *Rough = nullptr,
        *Sheen = nullptr, *Normal = nullptr, *EyeColor = nullptr;
    for (UMaterialExpression* Expression : Material->GetExpressions())
    {
        auto* Custom = Cast<UMaterialExpressionCustom>(Expression);
        if (!Custom)
        {
            continue;
        }
        const FString& Code = Custom->Code;
        if (Code.Contains(TEXT("camo")))
            Base = Custom;
        else if (Code.Contains(TEXT("FinishColor")))
            EyeColor = Custom;
        else if (Code.Contains(TEXT("upperIsland")))
            Eye = Custom;
        else if (Code.Contains(TEXT("Finish >= 11.5")) || Code.Contains(TEXT("Finish < 11.5")) || Code.Contains(TEXT("blahaj-metal")))
            Metal = Custom;
        else if (Code.Contains(TEXT("lerp(0.84")))
            Rough = Custom;
        else if (Code.Contains(TEXT("Reflection")))
            Sheen = Custom;
        else if (Code.Contains(TEXT("Detail.rgb")))
            Normal = Custom;
    }
    if (!Base || !Eye || !Metal || !Rough || !Sheen || !EyeColor)
    {
        return FString::Printf(TEXT("%s: unexpected shader layout (base %d eye %d metal %d rough %d sheen %d)."),
            *Material->GetName(), Base != nullptr, Eye != nullptr, Metal != nullptr, Rough != nullptr, Sheen != nullptr);
    }
    UMaterialExpression* Heart = SourceOf(Eye, TEXT("Enabled"));
    // Eyes are per bag now: point the toggle at this bag's own <Key>Eyes parameter.
    auto* EyesParam = Cast<UMaterialExpressionCollectionParameter>(Heart);
    if (!EyesParam || !EyesParam->Collection)
    {
        return Material->GetName() + TEXT(": the eye toggle is not a collection parameter.");
    }
    const FName EyesName(*(Key + TEXT("Eyes")));
    if (!EyesParam->Collection->GetScalarParameterByName(EyesName))
    {
        return Material->GetName() + TEXT(": the collection has no ") + EyesName.ToString() + TEXT(" parameter.");
    }
    UMaterialExpression* Fabric = SourceOf(Base, TEXT("Fabric"));
    if (!Heart || !Fabric)
    {
        return Material->GetName() + TEXT(": could not find the Heart Eyes or fabric inputs.");
    }

    // Keep the Standard bag's "untouched default" line exactly as authored.
    FString DefaultLine;
    TArray<FString> Lines;
    Base->Code.ParseIntoArrayLines(Lines);
    for (const FString& Line : Lines)
    {
        if (Line.Contains(TEXT("length(Tint.rgb")))
        {
            DefaultLine = Line + TEXT("\n");
        }
    }

    Material->PreEditChange(nullptr);

    UMaterialExpressionTextureObject* FabricTex = nullptr;
    if (UMaterialExpression* Existing = SourceOf(Base, TEXT("FabricTex")))
    {
        FabricTex = Cast<UMaterialExpressionTextureObject>(Existing);
    }
    if (!FabricTex)
    {
        FabricTex = Cast<UMaterialExpressionTextureObject>(UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionTextureObject::StaticClass(), -700, -1600));
    }
    if (!FabricTex)
    {
        return Material->GetName() + TEXT(": could not add the fabric texture object.");
    }
    FabricTex->Texture = FabricTexture;
    FabricTex->SamplerType = SAMPLERTYPE_Color;

    SetInput(Base, TEXT("FabricTex"), FabricTex);
    SetInput(Base, TEXT("HeartEyes"), Heart);
    // Pattern textures for the printed finishes.
    auto TextureInput = [&](FName Name, UTexture* Texture, int32 Y) -> bool
    {
        auto* Object = Cast<UMaterialExpressionTextureObject>(SourceOf(Base, Name));
        if (!Object)
        {
            Object = Cast<UMaterialExpressionTextureObject>(UMaterialEditingLibrary::CreateMaterialExpression(
                Material, UMaterialExpressionTextureObject::StaticClass(), -700, Y));
        }
        if (!Object)
        {
            return false;
        }
        Object->Texture = Texture;
        Object->SamplerType = SAMPLERTYPE_Color;
        SetInput(Base, Name, Object);
        return true;
    };
    if (!TextureInput(TEXT("Kawaii"), KawaiiTexture, -1850) || !TextureInput(TEXT("Celeste"), CelesteTexture, -2100))
    {
        return Material->GetName() + TEXT(": could not add the pattern textures.");
    }

    Base->Code = FString(BaseHead) + DefaultLine + BaseBody;

    EyesParam->ParameterName = EyesName;
    EyesParam->ParameterId = EyesParam->Collection->GetParameterId(EyesName);
    Eye->Code = EyeCode;
    SetInput(EyeColor, TEXT("Style"), Heart);
    EyeColor->Code = EyeColorCode;

    SetInput(Metal, TEXT("Fabric"), Fabric);
    SetInput(Metal, TEXT("Heart"), Heart);
    Metal->Code = MetalCode;

    Rough->Code = RoughCode;

    UMaterialExpression* NormalWS = SourceOf(Sheen, TEXT("Normal"));
    if (!NormalWS)
    {
        NormalWS = UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionPixelNormalWS::StaticClass(), -450, 1500);
    }
    UMaterialExpression* View = SourceOf(Sheen, TEXT("View"));
    if (!View)
    {
        View = UMaterialEditingLibrary::CreateMaterialExpression(
            Material, UMaterialExpressionCameraVectorWS::StaticClass(), -450, 1650);
    }
    if (!NormalWS || !View)
    {
        return Material->GetName() + TEXT(": could not add the reflection inputs.");
    }
    SetInput(Sheen, TEXT("Normal"), NormalWS);
    SetInput(Sheen, TEXT("View"), View);
    Sheen->Code = SheenCode;

    if (Normal)
    {
        Normal->Code = NormalCode;
    }

    for (UMaterialExpressionCustom* Custom : { Base, Eye, Metal, Rough, Sheen, Normal, EyeColor })
    {
        if (Custom)
        {
            Custom->PostEditChange();
        }
    }
    Material->PostEditChange();
    UMaterialEditingLibrary::RecompileMaterial(Material);
    Material->MarkPackageDirty();
    return FString();
}
