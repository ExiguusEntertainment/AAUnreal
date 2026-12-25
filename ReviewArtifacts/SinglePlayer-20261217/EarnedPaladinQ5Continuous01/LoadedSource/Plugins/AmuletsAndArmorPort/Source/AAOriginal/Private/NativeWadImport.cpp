#include "NativeWadMapHazard.h"
#include "NativeWadImport.h"
#include "NativeWadAmbient.h"
#include "NativeWadArt.h"
#include "NativeWadArtEditor.h"
#include "NativeWadReservedPalette.h"
#include "NativeWadSpriteLighting.h"
#include "Misc/OutputDevice.h"
#include "UObject/Linker.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "NativeWadCreatureArt.h"
#include "NativeWadSpellFeedback.h"
#include "NativeWadItemFeedback.h"
#include "NativeWadEffectIconsEditor.h"
#include "NativeWadCharacterMiniatureEditor.h"
#include "Misc/FeedbackContext.h"
#include "MaterialDomain.h"

#include "Engine/Scene.h"

void ConfigureWadLumen(FPostProcessSettings& Settings)
{
    Settings.bOverride_DynamicGlobalIlluminationMethod = true;
    Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
    Settings.bOverride_ReflectionMethod = true;
    Settings.ReflectionMethod = EReflectionMethod::Lumen;
    Settings.bOverride_LumenSceneDetail = true;
    Settings.LumenSceneDetail = 3.0f;
    Settings.bOverride_LumenSceneLightingUpdateSpeed = true;
    Settings.LumenSceneLightingUpdateSpeed = 4.0f;
    Settings.bOverride_LumenFinalGatherLightingUpdateSpeed = true;
    Settings.LumenFinalGatherLightingUpdateSpeed = 4.0f;
    ConfigureWadExposure(Settings);
}

void ConfigureWadExposure(FPostProcessSettings& Settings)
{
    Settings.bOverride_AutoExposureMinBrightness = true;
    Settings.bOverride_AutoExposureMaxBrightness = true;
    Settings.AutoExposureMinBrightness = 0.0f;
    Settings.AutoExposureMaxBrightness = 0.0f;
    Settings.bOverride_AutoExposureMethod = true;
    Settings.AutoExposureMethod = AEM_Manual;
    Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Settings.AutoExposureApplyPhysicalCameraExposure = false;
    Settings.bOverride_AutoExposureBias = true;
    Settings.AutoExposureBias = 0.0f;
    Settings.bOverride_AutoExposureBiasCurve = true;
    Settings.AutoExposureBiasCurve = nullptr;
    Settings.bOverride_LocalExposureHighlightContrastScale = true;
    Settings.bOverride_LocalExposureShadowContrastScale = true;
    Settings.LocalExposureHighlightContrastScale = 1.0f;
    Settings.LocalExposureShadowContrastScale = 1.0f;
}

#if WITH_EDITOR

#include "AssetCompilingManager.h"
#include "NativeWadArt.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DoomWadLoader.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/Level.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "MaterialShared.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialInstanceConstant.h"
#include "MeshDescription.h"
#include "Misc/DefaultValueHelper.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "NativeWadEncounter.h"
#include "NativeWadCheckpoint.h"
#include "NativeWadHudData.h"
#include "NativeWadItemSource.h"
#include "NativeWadLevel.h"
#include "NativeWadLook.h"
#include "NativeWadNightVision.h"
#include "NativeWadShaderReadiness.h"
#include "NativeWadPlayer.h"
#include "NativeWadPickupMetadata.h"
#include "NativeWadScenery.h"
#include "NativeWadScenerySource.h"
#include "NativeWadLightSource.h"
#include "NativeWadTown.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConvexElem.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshCompiler.h"
#include "TextureResource.h"
#include "UObject/SavePackage.h"
#include "WadSurfaceTextures.h"

struct FAAWadNativeImport;

bool ConfigureNativeWadEffectTranslucency(UMaterial& Material,bool& bChanged,bool bApply)
{
    bChanged=false;
    auto* Emission=Material.GetEditorOnlyData()->EmissiveColor.Expression;UTexture2D* ReservedColor=nullptr;
    if(NativeWadReservedPalette::IsKnownGraph(Material,ReservedColor)){Emission=CastChecked<UMaterialExpressionCustom>(Emission)->Inputs[0].Input.Expression;}
    auto* Emissive=Cast<UMaterialExpressionMultiply>(Emission);
    auto* Sample=Emissive?Cast<UMaterialExpressionTextureSample>(Emissive->A.Expression):nullptr;
    if(!Sample||Material.GetShadingModels()!=FMaterialShadingModelField(MSM_Unlit)||!Material.TwoSided){return false;}
    if(Material.BlendMode==BLEND_Translucent)
    {
        const auto* Alpha=Cast<UMaterialExpressionMultiply>(Material.GetEditorOnlyData()->Opacity.Expression);
        return Alpha&&Alpha->A.Expression==Sample&&Alpha->A.OutputIndex==4&&!Alpha->B.Expression&&Alpha->ConstB==0.5f;
    }
    if(Material.BlendMode!=BLEND_Masked||Material.GetEditorOnlyData()->OpacityMask.Expression!=Sample
       ||Material.GetEditorOnlyData()->OpacityMask.OutputIndex!=4||Material.GetEditorOnlyData()->Opacity.Expression){return false;}
    // Preserve the sample, source pixels/palette, emission graph (including
    // existing CPD migration), parameter identities and every other output.
    // This is explicit native alpha, never an emulation of TRANSLUC.DAT.
    if(!bApply){return true;}
    Material.Modify();auto* Alpha=NewObject<UMaterialExpressionMultiply>(&Material);
    Alpha->A.Connect(4,Sample);Alpha->ConstB=0.5f;Material.GetExpressionCollection().AddExpression(Alpha);
    Material.GetEditorOnlyData()->Opacity.Connect(0,Alpha);Material.GetEditorOnlyData()->OpacityMask.Expression=nullptr;
    Material.GetEditorOnlyData()->OpacityMask.OutputIndex=0;Material.BlendMode=BLEND_Translucent;
    Material.MarkPackageDirty();Material.PostEditChange();bChanged=true;return true;
}

namespace
{
    UTexture2D* SaveInterfaceTexture(FAAWadNativeImport& Import, const TCHAR* Folder, const FString& Name,
        FIntPoint Size, const TArray<FColor>& Pixels);
    constexpr EObjectFlags AssetFlags = RF_Public | RF_Standalone | RF_Transactional;
    constexpr float SlabThickness = 10.0f;
    constexpr float WallMeshSize = 128.0f;
    constexpr uint16 DoorMarker = 1500;
    constexpr uint16 DoorLockMarker = 1501;
    constexpr uint16 LevelLinkMarker = 1518;
    constexpr uint16 DoorRequiredItemMarker = 1527;
    constexpr uint16 TwoSidedLine = 0x0004;
    constexpr float TicksPerSecond = 70.0f;
    const FName SurfaceSlot(TEXT("Surface"));
    const FName ShellSlot(TEXT("LightingShell"));
    constexpr const TCHAR* ShellMaterialPackage = TEXT("/Game/AAReview/M_AANativeLightingShell");

    UMaterial* LoadOrCreateLightingShell()
    {
        const FString ObjectPath = FString(ShellMaterialPackage) + TEXT(".M_AANativeLightingShell");
        if (FPackageName::DoesPackageExist(ShellMaterialPackage))
        {
            return LoadObject<UMaterial>(nullptr, *ObjectPath);
        }
        UPackage* Package = CreatePackage(ShellMaterialPackage);
        const FName Name(TEXT("M_AANativeLightingShell"));
        if (UMaterial* Existing = FindObject<UMaterial>(Package, *Name.ToString()))
        {
            return Existing;
        }
        UMaterial* Material = NewObject<UMaterial>(Package, Name, AssetFlags);
        // Distance-field generation uses opaque and masked triangles. The zero mask keeps
        // these closing faces out of the raster/depth passes where they overlap actual walls and flats.
        Material->BlendMode = BLEND_Masked;
        Material->SetShadingModel(MSM_Unlit);
        auto* Mask = NewObject<UMaterialExpressionConstant>(Material);
        Mask->R = 0.0f;
        Material->GetExpressionCollection().AddExpression(Mask);
        Material->GetEditorOnlyData()->OpacityMask.Connect(0, Mask);
        Material->PostEditChange();
        Material->MarkPackageDirty();
        FAssetRegistryModule::AssetCreated(Material);
        return Material;
    }

    // The generated front lies at Y0 for walls and Z0 for flats. Keep its exact vertices,
    // UVs and material slot, and assign the backs and side caps to their own section.
    bool SplitLightingShell(UStaticMesh& Mesh, FMeshDescription& Description, int32 FrontAxis, UMaterial& Shell)
    {
        if (Description.PolygonGroups().Num() != 1 || Description.Polygons().Num() == 0 || Mesh.GetStaticMaterials().Num() != 1)
        {
            return false;
        }
        FStaticMeshAttributes Attributes(Description);
        const auto Positions = Attributes.GetVertexPositions();
        TArray<FPolygonID> Caps;
        for (const FPolygonID Polygon : Description.Polygons().GetElementIDs())
        {
            for (const FVertexInstanceID Corner : Description.GetPolygonVertexInstances(Polygon))
            {
                if (!FMath::IsNearlyZero(Positions[Description.GetVertexInstanceVertex(Corner)][FrontAxis]))
                {
                    Caps.Add(Polygon);
                    break;
                }
            }
        }
        if (Caps.IsEmpty() || Caps.Num() == Description.Polygons().Num())
        {
            return false;
        }
        const FPolygonGroupID Group = Description.CreatePolygonGroup();
        Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ShellSlot;
        for (const FPolygonID Polygon : Caps)
        {
            Description.SetPolygonPolygonGroup(Polygon, Group);
        }
        Mesh.GetStaticMaterials().Emplace(&Shell, ShellSlot, ShellSlot);
        Mesh.GetSectionInfoMap().Set(0, 1, FMeshSectionInfo(1));
        Mesh.GetOriginalSectionInfoMap().Set(0, 1, FMeshSectionInfo(1));
        return true;
    }

    struct FWadMeshDescription
    {
        FMeshDescription Description;
        FStaticMeshAttributes Attributes{Description};
        FPolygonGroupID Group;

        FWadMeshDescription()
        {
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            Group = Description.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = SurfaceSlot;
        }

        FVertexID AddVertex(const FVector3f& Position)
        {
            const FVertexID Vertex = Description.CreateVertex();
            Attributes.GetVertexPositions()[Vertex] = Position;
            return Vertex;
        }

        void AddTriangle(const TStaticArray<FVertexID, 3>& Vertices, const TStaticArray<FVector2f, 3>& UVs)
        {
            const auto Positions = Attributes.GetVertexPositions();
            const FVector3f Edge = Positions[Vertices[1]] - Positions[Vertices[0]];
            const FVector3f Other = Positions[Vertices[2]] - Positions[Vertices[0]];
            const FVector3f Normal = FVector3f::CrossProduct(Other, Edge).GetSafeNormal();
            if (Normal.IsNearlyZero())
            {
                return;
            }
            const FVector2f Delta = UVs[1] - UVs[0];
            const FVector2f OtherDelta = UVs[2] - UVs[0];
            const float UVSign = FMath::Sign(Delta.X * OtherDelta.Y - Delta.Y * OtherDelta.X);
            const FVector3f Tangent = (UVSign * (OtherDelta.Y * Edge - Delta.Y * Other)).GetSafeNormal(UE_SMALL_NUMBER, Edge.GetSafeNormal());
            FVertexInstanceID Corners[3];
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertices[Index]);
                Attributes.GetVertexInstanceNormals()[Corner] = Normal;
                Attributes.GetVertexInstanceTangents()[Corner] = Tangent;
                Attributes.GetVertexInstanceBinormalSigns()[Corner] = -UVSign;
                Attributes.GetVertexInstanceUVs().Set(Corner, 0, UVs[Index]);
                Corners[Index] = Corner;
            }
            Description.CreateTriangle(Group, Corners);
        }

        void AddQuad(FVertexID A, FVertexID B, FVertexID C, FVertexID D)
        {
            AddTriangle({A, B, C}, {FVector2f(0,0), FVector2f(0,-1), FVector2f(1,-1)});
            AddTriangle({A, C, D}, {FVector2f(0,0), FVector2f(1,-1), FVector2f(1,0)});
        }
    };

    bool SaveAsset(UObject& Asset, const TCHAR* Extension)
    {
        UPackage* Package = Asset.GetOutermost();
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), Extension);
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, &Asset, *Filename, Args);
    }

    bool HasTexture(const FString& Name)
    {
        return !Name.IsEmpty() && Name != TEXT("-") && !Name.StartsWith(TEXT("F_SKY"));
    }

    bool ContainsPoint(const FDoomWadSectorFootprint& Footprint, const FVector2D& Point)
    {
        for (int32 Index = 0; Index < Footprint.Triangles.Num(); Index += 3)
        {
            const FVector2D& A = Footprint.Vertices[Footprint.Triangles[Index]];
            const FVector2D& B = Footprint.Vertices[Footprint.Triangles[Index + 1]];
            const FVector2D& C = Footprint.Vertices[Footprint.Triangles[Index + 2]];
            if (FVector2D::CrossProduct(B - A, Point - A) >= 0.0
                && FVector2D::CrossProduct(C - B, Point - B) >= 0.0
                && FVector2D::CrossProduct(A - C, Point - C) >= 0.0)
            {
                return true;
            }
        }
        return false;
    }
}

struct FAAWadNativeImport
{
    FString AssetRoot;
    TMap<FString, UTexture2D*> Textures;
    TMap<FString, UMaterialInterface*> Materials;
    TArray<UObject*> AssetsToSave;
    bool bArtManifestLoaded=false;
    TMap<FString,FWadArtRequest> ArtManifest;
    TStaticArray<UMaterialInterface*, 3> Parents;
    TStaticArray<UStaticMesh*, 3> WallMeshes;
    bool bAssetError = false;

    static bool BuildDoors(const FDoomWadMapData& Map, TArray<FAAWadNativeDoor>& Doors, FOutputDevice& Output)
    {
        TArray<int32> Markers;
        for (int32 Index = 0; Index < Map.Things.Num(); ++Index)
        {
            const FWadThing& Thing = Map.Things[Index];
            if (Thing.Type == DoorMarker || ((Thing.Type == DoorLockMarker || Thing.Type == DoorRequiredItemMarker) && Thing.Flags != 0))
            {
                Markers.Add(Index);
            }
        }
        if (Markers.IsEmpty())
        {
            return true;
        }

        TMap<int32, int32> MarkerSectors;
        TArray<int16> Ceilings;
        Ceilings.Reserve(Map.Sectors.Num());
        for (int32 Sector = 0; Sector < Map.Sectors.Num(); ++Sector)
        {
            Ceilings.Add(Map.Sectors[Sector].CeilingHeight);
            FDoomWadSectorFootprint Footprint;
            if (!UDoomWadLoader::GetLastWadSectorFootprint(Sector, Footprint))
            {
                continue;
            }
            for (const int32 Marker : Markers)
            {
                const FWadThing& Thing = Map.Things[Marker];
                if (ContainsPoint(Footprint, FVector2D(Thing.X, Thing.Y)))
                {
                    if (MarkerSectors.Contains(Marker))
                    {
                        Output.Logf(TEXT("WAD door marker %d touches multiple sectors."), Marker);
                        return false;
                    }
                    MarkerSectors.Add(Marker, Sector);
                }
            }
        }
        TSet<int32> RestrictedSectors;
        TMap<int32, int32> LockStrengths;
        TMap<int32, int32> RequiredItems;
        for (const int32 Marker : Markers)
        {
            if (const int32* Sector = MarkerSectors.Find(Marker); Sector && Map.Things[Marker].Type != DoorMarker)
            {
                RestrictedSectors.Add(*Sector);
                if (Map.Things[Marker].Type == DoorRequiredItemMarker)
                {
                    RequiredItems.Add(*Sector, Map.Things[Marker].Flags);
                    LockStrengths.Add(*Sector, NativeWadRules::AbsoluteDoorLock);
                }
                else
                {
                    const int32 Strength = Map.Things[Marker].Flags;
                    if (Strength == 255 || LockStrengths.FindRef(*Sector) != NativeWadRules::AbsoluteDoorLock)
                    { LockStrengths.Add(*Sector, Strength == 255 ? NativeWadRules::AbsoluteDoorLock : FMath::Clamp(LockStrengths.FindRef(*Sector) + Strength, 0, 255)); }
                }
            }
        }
        for (const int32 Marker : Markers)
        {
            if (Map.Things[Marker].Type != DoorMarker)
            {
                continue;
            }
            const int32* Sector = MarkerSectors.Find(Marker);
            if (!Sector || Doors.ContainsByPredicate([Sector](const FAAWadNativeDoor& Door) { return Door.Sector == *Sector; }))
            {
                Output.Logf(TEXT("WAD door marker %d has no unique sector."), Marker);
                return false;
            }
            int32 LowestCeiling = MAX_int32;
            for (const FWadLineDef& Line : Map.Lines)
            {
                if ((Line.Flags & TwoSidedLine) == 0)
                {
                    continue;
                }
                const int32 Front = Map.GetSectorForSide(Line.Side[0]);
                const int32 Back = Map.GetSectorForSide(Line.Side[1]);
                const int32 Neighbor = Front == *Sector ? Back : Back == *Sector ? Front : INDEX_NONE;
                if (Ceilings.IsValidIndex(Neighbor) && Neighbor != *Sector)
                {
                    LowestCeiling = FMath::Min(LowestCeiling, int32(Ceilings[Neighbor]));
                }
            }
            const int16 Floor = Map.Sectors[*Sector].FloorHeight;
            if (LowestCeiling == MAX_int32 || LowestCeiling - 16 <= Floor)
            {
                Output.Logf(TEXT("WAD door sector %d has no valid open height."), *Sector);
                return false;
            }
            // The original loader leaves a 16-unit lip and uses a 70 Hz game clock.
            Doors.Add({ *Sector, Marker, float(Floor), float(LowestCeiling - 16),
                105.0f / TicksPerSecond, 140.0f / TicksPerSecond,
                RestrictedSectors.Contains(*Sector), RequiredItems.FindRef(*Sector), LockStrengths.FindRef(*Sector) });
            Ceilings[*Sector] = Floor;
        }
        return true;
    }

    static bool MatchesTopology(const ANativeWadLevel& Actor, const FDoomWadMapData& Map)
    {
        if (Actor.Sectors.Num() != Map.Sectors.Num() || Actor.Vertices.Num() != Map.Vertices.Num()
            || Actor.Lines.Num() != Map.Lines.Num() || Actor.Sides.Num() != Map.Sides.Num())
        {
            return false;
        }
        for (int32 Index = 0; Index < Map.Vertices.Num(); ++Index)
        {
            if (Actor.Vertices[Index] != FIntPoint(Map.Vertices[Index].X, Map.Vertices[Index].Y))
            {
                return false;
            }
        }
        for (int32 Index = 0; Index < Map.Lines.Num(); ++Index)
        {
            const FWadLineDef& Line = Map.Lines[Index];
            const FAAWadNativeLine& Saved = Actor.Lines[Index];
            if (Saved.Endpoints != FIntPoint(Line.From, Line.To) || Saved.Sides != FIntPoint(Line.Side[0], Line.Side[1])
                || Saved.Flags != Line.Flags)
            {
                return false;
            }
        }
        for (int32 Index = 0; Index < Map.Sides.Num(); ++Index)
        {
            if (Actor.Sides[Index].Sector != Map.GetSectorForSide(Index))
            {
                return false;
            }
        }
        return true;
    }

    static ANativeWadLevel* FindMatchingLevel(UWorld& World, const FDoomWadMapData& Map)
    {
        TActorIterator<ANativeWadLevel> Levels(&World);
        if (!Levels || !MatchesTopology(**Levels, Map))
        {
            return nullptr;
        }
        ANativeWadLevel* Actor = *Levels;
        ++Levels;
        return Levels ? nullptr : Actor;
    }

    static void SetOutdoorSectors(ANativeWadLevel& Actor, const FDoomWadMapData& Map)
    {
        for (int32 Index = 0; Index < Map.Sectors.Num(); ++Index)
        {
            FString Floor;
            FString Ceiling;
            UDoomWadLoader::GetLastWadSectorTextureNames(Index, Floor, Ceiling);
            Actor.Sectors[Index].bOutside = Ceiling.StartsWith(TEXT("F_SKY")) || (Map.Sectors[Index].Trigger & 1) != 0;
        }
        Actor.bUseSectorLightingRules = true;
    }

    static bool AddPlayerStart(UWorld& World, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        const FWadThing* Start = Map.Things.FindByPredicate([](const FWadThing& Thing) { return Thing.Type == 1; });
        if (!Start)
        {
            Output.Log(TEXT("The source map has no player-one start."));
            return false;
        }
        const FVector2D XY(Start->X, Start->Y);
        int32 Sector = INDEX_NONE;
        for (int32 Index = 0; Index < Map.Sectors.Num(); ++Index)
        {
            FDoomWadSectorFootprint Footprint;
            if (UDoomWadLoader::GetLastWadSectorFootprint(Index, Footprint) && ContainsPoint(Footprint, XY))
            {
                Sector = Index;
                break;
            }
        }
        if (Sector == INDEX_NONE)
        {
            Output.Log(TEXT("The source player start falls outside the sector footprints."));
            return false;
        }
        for (TActorIterator<APlayerStart> Existing(&World); Existing; ++Existing)
        {
            if (Existing->PlayerStartTag == TEXT("AA.PlayerOne"))
            {
                return true;
            }
            Output.Log(TEXT("The level already contains a user-authored Player Start."));
            return true;
        }
        const FVector Position(XY, Map.Sectors[Sector].FloorHeight + ANativeWadPlayer::CapsuleHalfHeight + 2.0);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        APlayerStart* PlayerStart = World.SpawnActor<APlayerStart>(Position, FRotator(0, Start->Angle * 45.0, 0), Params);
        if (!PlayerStart)
        {
            return false;
        }
        PlayerStart->GetCapsuleComponent()->SetCapsuleSize(ANativeWadPlayer::CapsuleRadius, ANativeWadPlayer::CapsuleHalfHeight);
        PlayerStart->PlayerStartTag = TEXT("AA.PlayerOne");
        PlayerStart->SetActorLabel(TEXT("Source Player One Start"));
        Output.Logf(TEXT("Imported player one start at (%d, %d) in sector %d."), Start->X, Start->Y, Sector);
        return true;
    }

    static bool BuildLevelLinks(const FDoomWadMapData& Map, TArray<FAAWadNativeLevelLink>& Links, FOutputDevice& Output)
    {
        for (int32 Index = 0; Index < Map.Things.Num(); ++Index)
        {
            const FWadThing& Thing = Map.Things[Index];
            if (Thing.Type != LevelLinkMarker || Thing.Flags == 0)
            {
                continue;
            }
            int32 Sector = INDEX_NONE;
            for (int32 Candidate = 0; Candidate < Map.Sectors.Num(); ++Candidate)
            {
                FDoomWadSectorFootprint Footprint;
                if (UDoomWadLoader::GetLastWadSectorFootprint(Candidate, Footprint)
                    && ContainsPoint(Footprint, FVector2D(Thing.X, Thing.Y)))
                {
                    Sector = Candidate;
                    break;
                }
            }
            if (Sector == INDEX_NONE)
            {
                Output.Logf(TEXT("WAD level link marker %d falls outside the sector footprints."), Index);
                return false;
            }
            Links.RemoveAll([Sector](const FAAWadNativeLevelLink& Link) { return Link.Sector == Sector; });
            // The source uses place IDs from 20000 up for hardcoded campaign screens.
            if (Thing.Flags >= 20000)
            {
                Links.Add({Sector, Index, {}, Thing.Flags});
                Output.Logf(TEXT("Imported WAD level link thing %d in sector %d to campaign form %d."), Index, Sector, Thing.Flags);
                continue;
            }
            const FString Destination = FString::Printf(TEXT("/Game/Maps/L%d.L%d"), Thing.Flags, Thing.Flags);
            Links.Add({Sector, Index, TSoftObjectPtr<UWorld>(FSoftObjectPath(Destination))});
            Output.Logf(TEXT("Imported WAD level link thing %d in sector %d to %s."), Index, Sector, *Destination);
        }
        return true;
    }

    bool InstallTerrainFriction(ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        // Saved editor worlds have not run BeginPlay's transient topology setup.
        // Build only the lookup cache before resolving original marker sectors.
        Actor.InitializeTopology();
        TArray<int32> Values;
        Values.Init(NativeWadRules::SourceNormalFriction, Actor.Sectors.Num());
        // Source primary special-object traversal follows original THINGS order.
        for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
        {
            const FWadThing& Thing = Map.Things[Id];
            int32 Value = INDEX_NONE;
            switch (Thing.Type)
            {
                case 1503: Value = 12; break;
                case 1504: Value = 2; break;
                case 1505: Value = 16; break;
                case 1506: Value = 24; break;
                case 1507: Value = 14; break;
                case 1543: Value = 24; break;
                default: continue;
            }
            const int32 Sector = Actor.FindWadSector(FVector2D(Actor.GetActorTransform().TransformPosition(FVector(Thing.X, Thing.Y, 0))));
            if (!Values.IsValidIndex(Sector))
            { Output.Logf(TEXT("Terrain marker %d (Thing %d) is outside the native footprints."), Thing.Type, Id); return false; }
            Values[Sector] = Value;
        }
        // Validate every authored marker before changing any saved metadata.
        Actor.Modify();
        for (int32 Index = 0; Index < Values.Num(); ++Index) { Actor.Sectors[Index].SourceFriction = Values[Index]; }
        return true;
    }

    bool InstallSurfaceEnvironment(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        FOutputDevice& Output)
    {
        if (!InstallTerrainFriction(Actor, Map, Output)) { return false; }
        constexpr int32 Water = 1505;
        constexpr int32 Lava = 1506;
        constexpr int32 Acid = 1543;
        constexpr int32 Depth = 1521;
        constexpr int32 FlowSlow = 1523;
        constexpr int32 FlowFast = 1525;
        constexpr int32 WallUpSlow = 1537;
        constexpr int32 WallDownFast = 1542;
        constexpr int32 WaterDepth = 20;
        constexpr double TexelsPerSourceScrollUnit = 70.0 / 64.0;
        TArray<uint8> Animation;
        int32 SideStart = 0, SectorStart = 0, SideCount = 0, SectorCount = 0;
        const auto ReadWord = [&Animation](int32 Offset)
        {
            return uint16(Animation[Offset] | (uint16(Animation[Offset + 1]) << 8));
        };
        if (Map.Things.ContainsByPredicate([](const FWadThing& Thing)
            { return (Thing.Type >= FlowSlow && Thing.Type <= FlowFast) || (Thing.Type >= WallUpSlow && Thing.Type <= WallDownFast); }))
        {
            FString Anims = FPaths::GetPath(WadPath) / TEXT("MAP.ANI");
            if (!FPaths::FileExists(Anims))
            {
                Anims = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAP.ANI");
            }
            if (!FFileHelper::LoadFileToArray(Animation, *Anims) || Animation.Num() < 24)
            {
                Output.Log(TEXT("Could not read the source map animation states."));
                return false;
            }
            // The legacy header includes four on-disk pointer slots. The state tables follow it.
            SideStart = 24 + 16 * ReadWord(0);
            SideCount = ReadWord(2);
            SectorCount = ReadWord(4);
            SectorStart = SideStart + 42 * SideCount;
            if (SectorStart + 66 * SectorCount > Animation.Num())
            {
                return false;
            }
        }
        Actor.ScrollingSides.Reset();
        Actor.ScrollingSectors.Reset();
        Actor.FlowSectors.Reset();
        for (FAAWadNativeSector& Sector : Actor.Sectors)
        {
            Sector.FloorDepth = 0;
            Sector.bWater = false;
            Sector.bLava = false;
            Sector.bAcid = false;
            Sector.FlowImpulse = FVector2D::ZeroVector;
            Sector.FloorScrollRate = FVector2D::ZeroVector;
        }
        for (FAAWadNativeSide& Side : Actor.Sides)
        {
            Side.ScrollRate = FVector2D::ZeroVector;
        }
        int32 WaterSectors = 0;
        for (const FWadThing& Thing : Map.Things)
        {
            const FVector2D Position(Thing.X, Thing.Y);
            if (Thing.Type == Water || Thing.Type == Lava || Thing.Type == Acid || Thing.Type == Depth
                || (Thing.Type >= FlowSlow && Thing.Type <= FlowFast))
            {
                const int32 Index = Actor.FindWadSector(Position);
                if (!Actor.Sectors.IsValidIndex(Index))
                {
                    Output.Logf(TEXT("Surface marker %d at %s is outside the map."), Thing.Type, *Position.ToString());
                    return false;
                }
                FAAWadNativeSector& Sector = Actor.Sectors[Index];
                if (Thing.Type == Water || Thing.Type == Lava || Thing.Type == Acid)
                {
                    Sector.bWater = Thing.Type == Water;
                    Sector.bLava = Thing.Type == Lava;
                    Sector.bAcid = Thing.Type == Acid;
                    Sector.FloorDepth = Sector.bAcid ? NativeWadRules::SourceAcidDepth : WaterDepth;
                    WaterSectors += Sector.bWater;
                }
                else if (Thing.Type == Depth)
                {
                    Sector.FloorDepth = Thing.Flags;
                }
                else
                {
                    const int32 State = (Thing.Type - FlowSlow) * 8 + Thing.Angle;
                    if (Thing.Angle >= 8 || State >= SectorCount)
                    {
                        return false;
                    }
                    const int32 Offset = SectorStart + 66 * State;
                    Sector.FloorScrollRate = TexelsPerSourceScrollUnit * FVector2D(int16(ReadWord(Offset + 26)), int16(ReadWord(Offset + 28)));
                    Sector.FlowImpulse = FVector2D(int16(ReadWord(Offset + 30)), int16(ReadWord(Offset + 32)));
                    Actor.ScrollingSectors.AddUnique(Index);
                    Actor.FlowSectors.AddUnique(Index);
                }
            }
            else if (Thing.Type >= WallUpSlow && Thing.Type <= WallDownFast)
            {
                const int32 State = Thing.Type - WallUpSlow;
                int32 BestSide = INDEX_NONE;
                double BestDistance = TNumericLimits<double>::Max();
                for (const FWadLineDef& Line : Map.Lines)
                {
                    const FWadVertex& From = Map.Vertices[Line.From];
                    const FWadVertex& To = Map.Vertices[Line.To];
                    const FVector2D A(From.X, From.Y), B(To.X, To.Y);
                    const FVector2D Edge = B - A;
                    if (Edge.IsNearlyZero())
                    {
                        continue;
                    }
                    const double Projection = FMath::Clamp(FVector2D::DotProduct(Position - A, Edge) / Edge.SizeSquared(), 0.0, 1.0);
                    const double Distance = (Position - (A + Edge * Projection)).SizeSquared();
                    const int32 Side = Line.Side[FVector2D::CrossProduct(Edge, Position - A) > 0 ? 1 : 0];
                    if (Distance < BestDistance && Actor.Sides.IsValidIndex(Side))
                    {
                        BestSide = Side;
                        BestDistance = Distance;
                    }
                }
                if (BestSide != INDEX_NONE && State < SideCount)
                {
                    const int32 Offset = SideStart + 42 * State;
                    Actor.Sides[BestSide].ScrollRate = TexelsPerSourceScrollUnit * FVector2D(
                        int16(ReadWord(Offset + 38)), int16(ReadWord(Offset + 40)));
                    Actor.ScrollingSides.AddUnique(BestSide);
                }
            }
        }
        bool bDepthChanged = false;
        for (int32 Index = 0; Index < Actor.Sectors.Num(); ++Index)
        {
            FAAWadNativeSector& Sector = Actor.Sectors[Index];
            if (!Sector.Floor || (!Sector.WalkingFloor && !Sector.FloorDepth))
            {
                continue;
            }
            if (Sector.FloorDepth)
            {
                if (!Sector.WalkingFloor)
                {
                    Sector.WalkingFloor = AddMesh(Actor, Sector.Floor->GetStaticMesh(),
                        FString::Printf(TEXT("WalkingFloor_%04d"), Index), true, false);
                    Sector.WalkingFloor->SetVisibility(false);
                    Sector.WalkingFloor->SetCastShadow(false);
                    Sector.WalkingFloor->RegisterComponent();
                }
                FVector Location = Sector.Floor->GetRelativeLocation();
                Location.Z -= Sector.FloorDepth;
                Sector.WalkingFloor->SetRelativeLocation(Location);
                Sector.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
            else
            {
                Sector.WalkingFloor->DestroyComponent();
                Sector.WalkingFloor = nullptr;
                Sector.Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            }
            bDepthChanged = true;
        }
        if (bDepthChanged)
        {
            for (int32 Index = 0; Index < Actor.Lines.Num(); ++Index)
            {
                Actor.UpdateLine(Index, true);
            }
        }
        Output.Logf(TEXT("Installed %d water markers, %d current sectors and %d scrolling sides."),
            WaterSectors, Actor.FlowSectors.Num(), Actor.ScrollingSides.Num());
        return true;
    }

    bool InstallL75AcidEnvironment(ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        Actor.InitializeTopology(); // Saved editor worlds have not run BeginPlay.
        constexpr int32 SectorIndex = 166;
        if (!Map.Things.IsValidIndex(281) || Map.Things[281].Type != 1543
            || Map.Things[281].X != 960 || Map.Things[281].Y != 392
            || !Map.Sectors.IsValidIndex(SectorIndex) || Map.Sectors[SectorIndex].FloorHeight != -20
            || (Map.Sectors[SectorIndex].Trigger & 2) || !Actor.Sectors.IsValidIndex(SectorIndex)
            || Actor.FindWadSector(FVector2D(Actor.GetActorTransform().TransformPosition(FVector(960,392,0)))) != SectorIndex)
        { Output.Log(TEXT("L75 acid refresh source marker/sector identity does not match the original map.")); return false; }
        int32 AcidMarkers = 0;
        for (const FWadThing& Thing : Map.Things)
        {
            AcidMarkers += Thing.Type == 1543 ? 1 : 0;
            if (Thing.Type == 1521 && Actor.FindWadSector(FVector2D(
                Actor.GetActorTransform().TransformPosition(FVector(Thing.X,Thing.Y,0)))) == SectorIndex)
            { Output.Log(TEXT("L75 acid refresh found an unexpected depth override.")); return false; }
        }
        FAAWadNativeSector& Sector = Actor.Sectors[SectorIndex];
        if (AcidMarkers != 1 || !Sector.Floor || !Sector.Floor->GetStaticMesh()) { return false; }
        Actor.Modify();
        Sector.bAcid = true;
        Sector.bWater = Sector.bLava = false;
        Sector.SourceFriction = 24;
        Sector.FloorDepth = NativeWadRules::SourceAcidDepth;
        if (!Sector.WalkingFloor)
        {
            Sector.WalkingFloor = AddMesh(Actor, Sector.Floor->GetStaticMesh(), TEXT("WalkingFloor_0166"), true, false);
            Sector.WalkingFloor->RegisterComponent();
        }
        Sector.WalkingFloor->SetVisibility(false);
        Sector.WalkingFloor->SetCastShadow(false);
        Sector.WalkingFloor->SetRelativeLocation(Sector.Floor->GetRelativeLocation() - FVector(0,0,Sector.FloorDepth));
        Sector.Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // Visible floor/wall meshes and materials stay unchanged. Only the
        // hidden walking floor and collision spans bordering this sector change.
        for (int32 Index = 0; Index < Actor.Lines.Num(); ++Index)
        {
            const FAAWadNativeLine& Line = Actor.Lines[Index];
            if (Map.GetSectorForSide(Line.Sides.X) == SectorIndex || Map.GetSectorForSide(Line.Sides.Y) == SectorIndex)
            { Actor.UpdateLineCollisionOnly(Index); }
        }
        Output.Log(TEXT("Installed original L75 acid sector166: depth30, friction24, raw200 Normal|Acid damage; visible geometry retained."));
        return true;
    }

    static bool InstallAmbientEmitters(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        FOutputDevice& Output)
    {
        Actor.InitializeTopology(); // Saved editor worlds have no BeginPlay footprint cache.
        TArray<FWadAmbientEmitter> Expected;
        for(int32 Id=0;Id<Map.Things.Num();++Id)
        {
            const FWadThing& Thing=Map.Things[Id];const auto Definition=ResolveWadAmbientMarker(Thing.Type);
            if(Definition.Sound==0){continue;}
            const int32 Sector=Actor.FindWadSector(FVector2D(Actor.GetActorTransform().TransformPosition(FVector(Thing.X,Thing.Y,0))));
            FVector2D Heights;const double Z=Actor.GetSectorSurfaceHeights(Sector,Heights)?Heights.X:0.0;
            FWadAmbientEmitter E;E.Position=FVector(Thing.X,Thing.Y,Z);E.Sound=Definition.Sound;E.Group=uint16(Thing.Flags);
            E.SourceThingId=Id;E.MarkerType=Thing.Type;E.Radius=Definition.Radius;E.MaxVolume=Definition.MaxVolume;E.bLoop=Definition.bLoop;
            Expected.Add(E);
        }
        TArray<FWadAmbientEmitter> Updated;
        if(!MergeWadAmbientEmitters(Actor.AmbientEmitters,Expected,Updated,Output)){return false;}
        TSet<int32> Required;
        for(const auto& E:Updated){if(!Actor.AmbientSamples.Contains(E.Sound)){Required.Add(E.Sound);}}
        FString Archive=FPaths::GetPath(WadPath)/TEXT("SOUNDS.RES");
        if(!FPaths::FileExists(Archive)){Archive=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/SOUNDS.RES");}
        TMap<int32,FWadSoundSample> Imported;TArray<int32> AllowedMissing=Required.Array();
        if(!ImportWadSoundSamples(Archive,Required,Imported,Output,AllowedMissing)){return false;}
        int32 Missing=0;
        for(int32 Id:Required)
        {
            if(!Imported.Contains(Id)){++Missing;Output.Logf(TEXT("Missing original ambient sample%d: retaining an explicit silent emitter; no substitution."),Id);}
        }
        Actor.Modify();Actor.AmbientEmitters=MoveTemp(Updated);
        for(auto& Pair:Imported){Actor.AmbientSamples.Add(Pair.Key,MoveTemp(Pair.Value));}
        Output.Logf(TEXT("Registered %d original ambient markers; retained %d custom emitters and existing sample overrides; %d newly requested samples are unavailable."),
            Expected.Num(),Actor.AmbientEmitters.Num()-Expected.Num(),Missing);
        return true;
    }

    bool InstallGameplay(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        TArray<FAAWadNativeLevelLink> Links;
        if (!BuildLevelLinks(Map, Links, Output) || !AddPlayerStart(World, Map, Output))
        {
            return false;
        }
        Actor.Modify();
        SetOutdoorSectors(Actor, Map);
        Actor.InitializeTopology();
        if (!InstallSurfaceEnvironment(Actor, Map, WadPath, Output) || !InstallDaySky(Actor, WadPath, Output)
            || !InstallAmbientEmitters(Actor, Map, WadPath, Output))
        {
            return false;
        }
        const FString MapName = FPaths::GetBaseFilename(WadPath).ToUpper();
        const bool bChurchQuestMap = MapName == TEXT("L25") || MapName == TEXT("L20") || MapName == TEXT("L60");
        const bool bRetreatMap = MapName == TEXT("L64") || MapName == TEXT("L65") || MapName == TEXT("L34")
            || MapName == TEXT("L152") || MapName == TEXT("L153");
        const bool bUndeadMap = MapName == TEXT("L231") || MapName == TEXT("L75") || MapName == TEXT("L10")
            || MapName == TEXT("L12");
        const bool bTempleMap = MapName == TEXT("L51") || MapName == TEXT("L52") || MapName == TEXT("L41") || MapName == TEXT("L44");
        const bool bLateCampaignMap = MapName == TEXT("L74") || MapName == TEXT("L73") || MapName == TEXT("L72")
            || MapName == TEXT("L32") || MapName == TEXT("L71") || MapName == TEXT("L70")
            || MapName == TEXT("L61") || MapName == TEXT("L40");
        const bool bJugurthaMap = MapName == TEXT("L30") || MapName == TEXT("L301") || MapName == TEXT("L531")
            || MapName == TEXT("L31") || MapName == TEXT("L22");
        const bool bExtendedScenery = bRetreatMap || bUndeadMap || bTempleMap || bLateCampaignMap;
        if ((MapName == TEXT("L30") && !InstallL30Slice(World, Actor, Map, WadPath, Output))
            || (MapName == TEXT("L151") && (!InstallL151Slice(World, Actor, Map, WadPath, Output)
                || !InstallL151Key(World, Actor, Map, Output)))
            || (MapName == TEXT("L301") && !InstallL301Encounter(World, Actor, Map, WadPath, Output))
            || (MapName == TEXT("L531") && !InstallL531Script(Actor, Map, WadPath, Output))
            || (MapName == TEXT("L31") && !InstallL31Script(Actor, Map, WadPath, Output))
            || (MapName == TEXT("L25") && !InstallL25Script(World, Actor, Map, WadPath, Output))
            || (MapName == TEXT("L20") && !InstallL20Script(Actor, Map, WadPath, Output))
            || ((bChurchQuestMap || bExtendedScenery) && !InstallScenery(World, Actor, Map, bExtendedScenery, Output))
            || !InstallOrdinaryScenery(World, Actor, Map, Output, WadPath)
            || !InstallSourceLightMetadata(World, Actor, Map, WadPath, Output)
            || (bChurchQuestMap && !InstallChurchEncounters(World, Actor, Map, WadPath, Output))
            || (MapName == TEXT("L60") && !InstallL60Script(World, Actor, Map, WadPath, Output))
            || (bRetreatMap && (!InstallRetreatScript(Actor, Map, WadPath, MapName, Output)
                || !InstallRetreatEncounters(World, Actor, Map, Output)))
            || ((MapName == TEXT("L34") || MapName == TEXT("L152") || MapName == TEXT("L153"))
                && !InstallCampaignCreatures(World, Actor, Map, WadPath, Output))
            || (bUndeadMap && !InstallUndeadQuest(World, Actor, Map, WadPath, MapName, Output))
            || (bTempleMap && !InstallTempleMap(World, Actor, Map, WadPath, MapName, Output))
            || (bLateCampaignMap && !InstallLateCampaignMap(World, Actor, Map, WadPath, MapName, Output))
            || (!bRetreatMap && !InstallRetreatEncounters(World, Actor, Map, Output, 1033))
            || (MapName == TEXT("L152") && !InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey6, TEXT("ElmoreKey6"), TEXT("L152 Key 6"), Output, FWadLevelCheckpoint::ElmoreKeysRevision))
            || (MapName == TEXT("L153") && (!InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey3, TEXT("ElmoreKey3"), TEXT("L153 Key 3"), Output)
                || !InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey8, TEXT("ElmoreKey8"), TEXT("L153 Key 8"), Output)
                || !InstallQuestPickup(World, Actor, Map, NativeWadRules::OrbOfDefense, TEXT("OrbOfDefense"), TEXT("L153 Orb of Defense"), Output)))
            || (MapName == TEXT("L22") && (!InstallL22Script(Actor, Map, WadPath, Output)
                || !InstallL22Journal(World, Actor, Map, Output)))
            || (bJugurthaMap && !InstallCampaignCreatures(World, Actor, Map, WadPath, Output))
            || !InstallAuthoredItems(World, Actor, Map, Output))
        {
            return false;
        }
        Actor.LevelLinks = MoveTemp(Links);
        AWorldSettings* Settings = World.GetWorldSettings();
        Settings->Modify();
        Settings->DefaultGameMode = ANativeWadGameMode::StaticClass();
        return true;
    }

    bool InstallAuthoredItems(UWorld& World, ANativeWadLevel& Level, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        Level.InitializeTopology();
        TSet<int32> Types;
        for (const FWadThing& Thing : Map.Things)
        {
            Types.Add(uint16(Thing.Type));
        }
        TMap<int32, FWadAuthoredItem> Items;
        if (!ReadWadAuthoredItems(Types, Items, Output))
        {
            return false;
        }
        if (Items.IsEmpty())
        {
            Output.Log(TEXT("This native WAD map has no authored inventory items."));
            return true;
        }
        auto* Catalog = LoadObject<UNativeWadHudData>(nullptr, UNativeWadHudData::ObjectPath);
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (!Catalog || !Plane)
        {
            Output.Log(TEXT("Import authored WAD items after AA.CreateClassicWadHUD."));
            return false;
        }

        TGuardValue<FString> AssetRootGuard(AssetRoot, TEXT("/Game/WadInterface/Inventory"));
        TMap<FName, ANativeWadPickup*> ExistingByTag;
        TMultiMap<FIntVector, ANativeWadPickup*> LegacyByPlacement;
        for (TActorIterator<ANativeWadPickup> It(&World); It; ++It)
        {
            if (It->Tags.IsEmpty() || It->GetCheckpointRevision() == FWadLevelCheckpoint::AuthoredItemsRevision)
            {
                if (!It->Tags.IsEmpty())
                {
                    ExistingByTag.Add(It->Tags[0], *It);
                }
                continue;
            }
            const FVector Location = It->GetActorLocation() - Level.GetActorLocation();
            LegacyByPlacement.Add({FMath::RoundToInt32(Location.X), FMath::RoundToInt32(Location.Y), It->GetItemType()}, *It);
        }
        TMap<FName, ANativeWadScenery*> SceneryByTag;
        for (TActorIterator<ANativeWadScenery> It(&World); It; ++It)
        {
            if (!It->Tags.IsEmpty())
            {
                SceneryByTag.Add(It->Tags[0], *It);
            }
        }

        TMap<FString, UMaterial*> ItemMaterials;
        TMap<int32, UTexture2D*> Icons;
        for (const auto& [Type, Item] : Items)
        {
            FWadArtRequest ItemArt;if(!ReadWadItemArtRequest(Type,Item.Picture,ItemArt,Output)){return false;}
            const FString Name = Item.AssetName();
            const FString MaterialName = TEXT("M_") + Name;
            const FString ImageName = TEXT("T_") + Name;
            const FString MaterialPackage = Item.WorldMaterialPackage();
            UMaterial*& Material = ItemMaterials.FindOrAdd(Item.AssetName());
            if (!Material)
            {
                Material = FPackageName::DoesPackageExist(MaterialPackage)
                    ? LoadObject<UMaterial>(nullptr, *(MaterialPackage + TEXT(".") + MaterialName))
                    : SpriteMaterialRequest(ItemArt);
            }
            if(!InterfaceIcon(Name,Item.Picture,Item.ColorTable,Type)){return false;}
            const FString ImagePackage = AssetRoot / TEXT("Things") / ImageName;
            const FString ImagePath = ImagePackage + TEXT(".") + ImageName;
            UTexture2D* Image = FindObject<UTexture2D>(nullptr, *ImagePath);
            if (!Image && FPackageName::DoesPackageExist(ImagePackage))
            {
                Image = LoadObject<UTexture2D>(nullptr, *ImagePath);
            }
            if (!Image || !Material || Image->Source.GetSizeX() <= 0 || Image->Source.GetSizeY() <= 0)
            {
                Output.Logf(TEXT("Could not build the authored art for WAD item %d."), Type);
                return false;
            }
            Icons.Add(Type, Image);
            if (!Catalog->Items.Contains(Type))
            {
                Catalog->Items.Add(Type, Image);
            }
            Catalog->ItemWeights.Add(Type, Item.Weight);
            FWadInventoryDetails& Details = Catalog->ItemDetails.Add(Type, Item.Details);
        Details.WorldRadius = Item.Radius;
            Details.WorldMaterial = Material;
            Details.SpriteSize = FIntPoint(int32(Image->Source.GetSizeX()), int32(Image->Source.GetSizeY()));
        }
        QueueSave(*Catalog);

        int32 Imported = 0;
        int32 Existing = 0;
        int32 Skipped = 0;
        for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
        {
            const FWadThing& Thing = Map.Things[Id];
            const int32 Type = uint16(Thing.Type);
            const FWadAuthoredItem* Item = Items.Find(Type);
            if (!Item)
            {
                continue;
            }
            const FIntVector Placement(Thing.X, Thing.Y, Type);
            if (ANativeWadPickup* const* Found = LegacyByPlacement.Find(Placement))
            {
                (*Found)->Modify();
                (*Found)->SetAccessoryData(uint16(Thing.Flags));
                LegacyByPlacement.RemoveSingle(Placement, *Found);
                ++Existing;
                continue;
            }
            const FVector2D XY(Thing.X, Thing.Y);
            int32 Sector = Level.FindWadSector(XY);
            if (Sector == INDEX_NONE)
            {
                Sector = FindSceneryWallSector(Map, XY);
            }
            FVector2D Heights;
            if (!Level.GetSectorSurfaceHeights(Sector, Heights))
            {
                Output.Logf(TEXT("WAD item Thing %d (type %d) has no containing sector."), Id, Type);
                ++Skipped;
                continue;
            }

            const UTexture2D* Image = Icons.FindChecked(Type);
            const FIntPoint Size(Image->Source.GetSizeX(), Image->Source.GetSizeY());
            const double HalfHeight = Size.Y * 0.5;
            const double Mount = Item->bHanging ? Heights.Y - HalfHeight : HalfHeight + FMath::Max(Heights.X,
                FMath::Min(Heights.X + (Item->bRaised ? 32.0 : 0.0), Heights.Y - Size.Y));
            const FString Label = FString::Printf(TEXT("WAD Item Thing %d"), Id);
            ANativeWadPickup* Pickup = ExistingByTag.FindRef(FName(*Label));
            if (!Pickup)
            {
                Pickup = ImportSliceThing<ANativeWadPickup>(World, Map, Id, Mount, *Label);
            }
            if (!Pickup)
            {
                return false;
            }
            Pickup->Modify();
            Pickup->SetActorLocation(Level.GetActorLocation() + FVector(XY, Mount));
            ANativeWadScenery* Scenery = SceneryByTag.FindRef(FName(*FString::Printf(TEXT("WAD Scenery Thing %d"), Id)));
            if (Scenery)
            {
                Scenery->Modify();
            }
            Pickup->ConfigureAuthored(Plane, ItemMaterials.FindChecked(Item->Picture), Type, FWadLevelCheckpoint::AuthoredItemsRevision,
                Size, Item->Radius, Item->bPassable, Scenery);
            Pickup->SetSourceMoveAttributes(Item->MoveAttributes);
            Pickup->SetAccessoryData(uint16(Thing.Flags)); // 3D_IO.C initializes source accessory data from raw map attributes.
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(NativeWadRules::CrossbowAmmo); ++Index)
            {
                const auto& Ammo = NativeWadRules::CrossbowAmmo[Index];
                if (Ammo.Quiver == Type || Ammo.Bolt == Type)
                {
                    const int32 Quantity = Ammo.Bolt == Type ? 1
                        : Thing.Flags > 0 ? Thing.Flags : NativeWadRules::NormalQuiverBolts;
                    Pickup->SetAuthoredAmmo(Index, Quantity);
                    break;
                }
            }
            USceneComponent* Surface = Item->bHanging ? Level.Sectors[Sector].Ceiling.Get() : Level.Sectors[Sector].Floor.Get();
            if (!Surface || !Pickup->AttachToComponent(Surface, FAttachmentTransformRules::KeepWorldTransform))
            {
                Output.Logf(TEXT("Could not mount WAD item Thing %d to sector %d."), Id, Sector);
                return false;
            }
            ++Imported;
        }
        Output.Logf(TEXT("Prepared %d authored inventory placements, kept %d existing pickups, and skipped %d without a sector."),
            Imported, Existing, Skipped);
        return true;
    }

    bool InstallRetreatScript(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        const FString& MapName, FOutputDevice& Output)
    {
        constexpr int32 L64Entries[] = {0, 1, 2, 3, 4, 201};
        constexpr int32 L65Entries[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 14, 15, 16, 17, 18, 19, 201, 202, 203, 204};
        constexpr int32 L34Entries[] = {0, 1, 2, 3, 4, 5, 200, 202, 203};
        constexpr int32 L152Entries[] = {0, 1, 2};
        constexpr int32 L153Entries[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
            20, 21, 22, 24, 25, 26, 27, 29};
        // Some script IDs are absent from the shipped SOUNDS.RES. Import any that a complete archive provides.
        constexpr int32 UnavailableSounds[] = {5, 15, 1508, 1510};
        const TConstArrayView<int32> Entries = MapName == TEXT("L64") ? TConstArrayView<int32>(L64Entries)
            : MapName == TEXT("L65") ? TConstArrayView<int32>(L65Entries)
            : MapName == TEXT("L152") ? TConstArrayView<int32>(L152Entries)
            : MapName == TEXT("L153") ? TConstArrayView<int32>(L153Entries) : TConstArrayView<int32>(L34Entries);
        return InstallCampaignScript(Actor, Map, WadPath, MapName, Entries, UnavailableSounds, Output);
    }

    bool InstallUndeadQuest(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        const FString& MapName, FOutputDevice& Output)
    {
        constexpr int32 UnavailableSounds[] = {3501};
        if (!InstallCampaignActivitiesFromMap(Actor, Map, WadPath, MapName, UnavailableSounds, Output)
            || !InstallCampaignCreatures(World, Actor, Map, WadPath, Output))
        {
            return false;
        }
        if (MapName == TEXT("L10"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey6, TEXT("Key6"), TEXT("L10 Key 6"), Output, 0, true);
        }
        if (MapName == TEXT("L12"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::Key1, TEXT("Key1"), TEXT("L12 Key 1"), Output) && InstallWizardQuestDrop(World, Actor, Map, false, Output);
        }
        return true;
    }

    bool InstallTempleMap(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        const FString& WadPath, const FString& MapName, FOutputDevice& Output)
    {
        if (!InstallCampaignActivitiesFromMap(Actor, Map, WadPath, MapName, {}, Output)
            || !InstallCampaignCreatures(World, Actor, Map, WadPath, Output))
        {
            return false;
        }
        if (MapName == TEXT("L41"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::Key9, TEXT("Key9"), TEXT("L41 Key 9"), Output)
                && InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey6, TEXT("Key6"), TEXT("L41 Key 6"), Output);
        }
        if (MapName == TEXT("L44"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey3, TEXT("Key3"), TEXT("L44 Key 3"), Output)
                && InstallWizardQuestDrop(World, Actor, Map, true, Output);
        }
        return true;
    }

    bool InstallCampaignCreatures(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        const FString& WadPath, FOutputDevice& Output, bool bPackedDruidsOnly = false, TConstArrayView<int32> OnlyTypes = {})
    {
        Actor.InitializeTopology(); // Saved editor maps have no transient sector cache yet.
        struct FGeneratorSource
        {
            int32 Type, X, Y, Angle, Interval, Random, MaxActive, MaxLike, Active, Count;
        };
        TArray<FGeneratorSource> Source;
        TArray<FString> Lines;
        const FString GeneratorPath = FPaths::ChangeExtension(WadPath, TEXT("GEN"));
        if (!FFileHelper::LoadFileToStringArray(Lines, *GeneratorPath))
        {
            Output.Logf(TEXT("Could not read the original generator file %s."), *GeneratorPath);
            return false;
        }
        for (const FString& Line : Lines)
        {
            FString Record = Line;
            int32 Comment;
            if (Record.FindChar(TCHAR(';'), Comment))
            {
                Record.LeftInline(Comment);
            }
            TArray<FString> Words;
            Record.ParseIntoArrayWS(Words);
            // The source only recognizes records that begin with G, so a stray comment prefix is harmless.
            if (Words.IsEmpty() || Words[0] != TEXT("G"))
            {
                continue;
            }
            int32 Fields[10];
            if (Words.Num() != 11)
            {
                Output.Logf(TEXT("Malformed generator record in %s: %s"), *GeneratorPath, *Line);
                return false;
            }
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fields); ++Index)
            {
                if (!FDefaultValueHelper::ParseInt(Words[Index + 1], Fields[Index]))
                {
                    Output.Logf(TEXT("Invalid generator value in %s: %s"), *GeneratorPath, *Line);
                    return false;
                }
            }
            Source.Add({Fields[0], Fields[1], Fields[2], Fields[3], Fields[4], Fields[5],
                Fields[6], Fields[7], Fields[8], Fields[9]});
        }
        constexpr int32 Apollo = 1010;
        constexpr int32 Boulder = 1026;
        const auto Creatures=GetWadCampaignCreatureSources();
        const FString MapName = FPaths::GetBaseFilename(WadPath);
        const bool bTargeted=bPackedDruidsOnly || !OnlyTypes.IsEmpty();
        Actor.InitializeTopology(); // Saved editor maps have no BeginPlay sector footprint cache.
        if (!bTargeted) { Actor.CreatureGenerators.Reset(); }
        UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        for (const FWadCampaignCreatureSource& Creature : Creatures)
        {
            if(!Creature.bGameplayEnabled || (!OnlyTypes.IsEmpty() && !OnlyTypes.Contains(Creature.Type))){continue;}
            const bool bPackedDruid = Creature.Type == 33787 || Creature.Type == 46075;
            const bool bPackedFamily=Creature.ArtName && (Creature.Type>>12)!=0;
            if (bPackedDruidsOnly && !bPackedDruid) { continue; }
            if (Creature.OnlyMap && !MapName.Equals(Creature.OnlyMap, ESearchCase::IgnoreCase))
            {
                continue;
            }
            const auto HasType = [&Creature](const auto& Entry) { return int32(uint16(Entry.Type)) == Creature.Type; };
            if (!Map.Things.ContainsByPredicate(HasType) && !Source.ContainsByPredicate(HasType))
            {
                continue;
            }
            FWadCreatureArtSet Art;if(!ResolveWadCampaignCreatureArt(Creature,Art,Output)){return false;}
            const auto LoadArt=[&](const FWadArtRequest& Request,FIntPoint* Size=nullptr)->UMaterialInterface*
            {
                const FString Path=AssetRoot/TEXT("Things/M_")+Request.AssetName;
                if (bTargeted && FPackageName::DoesPackageExist(Path))
                {
                    auto* Existing=LoadObject<UMaterialInterface>(nullptr,*(Path+TEXT(".M_")+Request.AssetName));
                    if (!Existing) { return nullptr; }
                    if (Size) { TArray<FColor> Pixels;if (!LoadWadSprite(Request.Picture,*Size,Pixels,Request.ColorTable)) { return nullptr; } }
                    return Existing; // Retain valid original or user-edited named assets.
                }
                return SpriteMaterialRequest(Request,Size);
            };
            FIntPoint Size;
            auto* Standing=LoadArt(Art.Standing,&Size);
            auto* Hurt=LoadArt(Art.Hurt);
            auto* Downed=LoadArt(Art.Downed);
            auto* Attacking=LoadArt(Art.Attacking);
            UMaterialInterface* Bolt=Creature.Bolt?LoadArt(Art.Bolt):nullptr;
            if (!Plane || !Standing || !Hurt || !Downed || !Attacking || (Creature.Bolt && !Bolt))
            {
                return false;
            }
            FWadEncounterProfile Profile;
            Profile.Name = Creature.Name;
            Profile.SourceType = Creature.Type;
            Profile.MaxHealth = Creature.Health;
            Profile.RetreatHealth = Creature.Retreat;
            Profile.MeleeDamage = Creature.Melee;
            Profile.MeleeDelayUpdates = 10;
            Profile.MeleeRange = FMath::Max(float(Creature.MeleeRange), Creature.Radius + ANativeWadPlayer::CapsuleRadius + 1.0f);
            Profile.CollisionRadius = Creature.Radius;
            Profile.CollisionHalfHeight = Size.Y * 0.5f;
            if (Creature.Type == 1017) { Profile.CollisionHalfHeight = FMath::Max(Profile.CollisionHalfHeight, Profile.CollisionRadius); }
            Profile.SpriteSize = FVector2D(Size);
            Profile.UpdateTicks = 7;
            Profile.WalkSpeed = Creature.Step * TicksPerSecond / 10.0f;
            Profile.VisionHalfAngle = Creature.Vision * 0.5f;
            Profile.BoltDamage = Creature.BoltDamage;
            Profile.MinBoltRange = Creature.Bolt ? 250.0f : 0.0f;
            Profile.BoltRange = Creature.Bolt ? 1000 : 0;
            Profile.HomingMissileType = Creature.HomingType;
            using NativeWadRules::DamageFlag;
            using NativeWadRules::EProjectileDamage;
            Profile.ApplySourceRules();
            if (Creature.Type == 1003)
            {
                Profile.RegenPerUpdate = 0;
                Profile.ResistanceMask = DamageFlag(EProjectileDamage::Poison);
            }
            if (Creature.Type == 1007)
            {
                Profile.RegenPerUpdate = 5;
                Profile.bResistsFire = true;
            }
            if (Creature.Type == 1020)
            {
                Profile.RegenPerUpdate = 3;
                Profile.BoltElement = uint8(EProjectileDamage::ManaDrain);
                Profile.ResistanceMask = DamageFlag(EProjectileDamage::ManaDrain) | DamageFlag(EProjectileDamage::Poison);
            }
            if (Creature.Type == 1036)
            {
                Profile.ArmorClass = 2;
                Profile.RegenPerUpdate = 2;
                Profile.ResistanceMask = uint8(0x7f & ~DamageFlag(EProjectileDamage::Electricity));
            }
            if (Creature.Type == 1002 || Creature.Type == 1006)
            {
                Profile.bKeepsBoltDistance = true;
                Profile.bResistsFire = Creature.Type == 1006;
                Profile.RegenPerUpdate = 2;
            }
            if (Creature.Type == Apollo)
            {
                Profile.bHomingPlasma = true;
                Profile.bKeepsBoltDistance = true;
                Profile.bResistsFire = true;
                Profile.bResistsAcidAndPoison = true;
                Profile.BoltRange = 2000;
                Profile.RegenPerUpdate = 0;
            }
            if (Creature.Type == 1011)
            {
                Profile.UpdateTicks = 4;
                Profile.RegenPerUpdate = 3;
                Profile.ArmorClass = 2;
            }
            if (Creature.Type == Boulder)
            {
                const TArray<FGeneratorSource> Rail = Source.FilterByPredicate(HasType);
                if (Rail.Num() != 2)
                {
                    Output.Log(TEXT("The boulder needs two authored generator positions."));
                    return false;
                }
                Profile.RailStart = FVector2D(Rail[0].X, Rail[0].Y);
                Profile.RailEnd = FVector2D(Rail[1].X, Rail[1].Y);
            }
            int32 Placed = 0;
            const double Offset = Profile.CollisionHalfHeight + 2.0 + (Creature.Type == 1012 ? 32.0 : 0.0);
            const auto Configure = [&](ANativeWadGuardian& Enemy)
            {
                if (bTargeted && Enemy.GetSourceType()==Creature.Type)
                {
                    const FTransform SpriteTransform=Enemy.Sprite->GetRelativeTransform();
                    UMaterialInterface* Current=Enemy.Sprite->GetMaterial(0);
                    const bool Custom=IsValid(Current) && Current!=Enemy.StandingMaterial && Current!=Enemy.DownedMaterial
                        && Current!=Enemy.AttackingMaterial && Current!=Enemy.HurtMaterial;
                    Enemy.Configure(Plane,Custom?Current:IsValid(Enemy.StandingMaterial)?Enemy.StandingMaterial.Get():Standing,
                        IsValid(Enemy.DownedMaterial)?Enemy.DownedMaterial.Get():Downed,
                        IsValid(Enemy.AttackingMaterial)?Enemy.AttackingMaterial.Get():Attacking,
                        IsValid(Enemy.HurtMaterial)?Enemy.HurtMaterial.Get():Hurt,
                        IsValid(Enemy.BoltMaterial)?Enemy.BoltMaterial.Get():Bolt,Profile);
                    Enemy.Sprite->SetRelativeTransform(SpriteTransform);
                }
                else { Enemy.Configure(Plane, Standing, Downed, Attacking, Hurt, Bolt, Profile); }
            };
            for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
            {
                const FWadThing& Thing = Map.Things[Id];
                if (!HasType(Thing))
                {
                    continue;
                }
                const int32 Sector = Actor.FindWadSector(FVector2D(Thing.X, Thing.Y));
                if (!Map.Sectors.IsValidIndex(Sector))
                {
                    return false;
                }
                const FString Label = FString::Printf(TEXT("WAD Creature Thing %d"), Id);
                // Adopt the two earlier slice actors, retaining their first checkpoint tag.
                const TCHAR* LegacyTag = MapName.Equals(TEXT("L30"), ESearchCase::IgnoreCase) && Id == 9 ? TEXT("L30 Elf Guardian")
                    : MapName.Equals(TEXT("L301"), ESearchCase::IgnoreCase) && Id == 246 ? TEXT("L301 Elf Guardian 246") : nullptr;
                ANativeWadGuardian* Enemy = nullptr;
                if (LegacyTag)
                {
                    for (TActorIterator<ANativeWadGuardian> Existing(&World); Existing; ++Existing)
                    {
                        if (Existing->ActorHasTag(FName(LegacyTag))) { Enemy = *Existing; break; }
                    }
                }
                if (bPackedFamily)
                {
                    for (TActorIterator<ANativeWadGuardian> Existing(&World); Existing; ++Existing)
                    {
                        const bool bThing = Existing->ActorHasTag(FName(*Label));
                        const bool bLegacyBoss = (Creature.Type==46075 && (Existing->GetSourceType()==46075
                            || Existing->GetEncounterName().Equals(TEXT("Jugurtha"),ESearchCase::IgnoreCase)))
                            || (Creature.Type==54268 && (Existing->GetSourceType()==54268
                            || Existing->GetEncounterName().Equals(TEXT("Mattan"),ESearchCase::IgnoreCase)
                            || Existing->GetEncounterName().Equals(TEXT("Mattan the Lich"),ESearchCase::IgnoreCase)));
                        const FVector ExistingPosition=Existing->GetActorLocation();
                        const bool bFullPlacement=Existing->GetSourceType()==Creature.Type
                            && FMath::IsNearlyEqual(ExistingPosition.X,double(Thing.X),0.01)
                            && FMath::IsNearlyEqual(ExistingPosition.Y,double(Thing.Y),0.01);
                        if (!bThing && !bLegacyBoss && !bFullPlacement) { continue; }
                        if (Enemy && Enemy != *Existing)
                        { Output.Log(TEXT("Ambiguous packed creature identity; refusing duplicate boss/Thing actors.")); return false; }
                        const int32 Basic=Creature.Type&0x0fff;
                        if (Existing->GetSourceType()!=0 && Existing->GetSourceType()!=Basic && Existing->GetSourceType()!=Creature.Type)
                        { Output.Log(TEXT("Packed creature refresh refuses a conflicting source identity.")); return false; }
                        Enemy = *Existing;
                    }
                    if (Enemy)
                    {
                        Enemy->Modify();
                        Enemy->Tags.AddUnique(FName(*Label)); // Keep the old primary checkpoint tag and transform.
                    }
                }
                if (Enemy && !bPackedFamily)
                {
                    Enemy->Modify();
                    Enemy->Tags.AddUnique(FName(*Label));
                    Enemy->SetActorLabel(Label);
                    Enemy->SetActorLocationAndRotation(FVector(Thing.X, Thing.Y, Actor.GetWalkingHeight(Sector) + Offset),
                        FRotator(0, Thing.Angle * 45.0, 0));
                }
                if (!Enemy) { Enemy = ImportSliceThing<ANativeWadGuardian>(World, Map, Id, Actor.GetWalkingHeight(Sector) + Offset, *Label); }
                if (!Enemy)
                {
                    return false;
                }
                const bool bWasDefeated = Enemy->IsDefeated();
                auto* Quest=Enemy->DefeatPickup.Get();
                const FTransform QuestTransform=IsValid(Quest)?Quest->GetActorTransform():FTransform::Identity;
                const bool QuestHidden=IsValid(Quest)&&Quest->IsHidden(),QuestCollision=IsValid(Quest)&&Quest->GetActorEnableCollision();
                Configure(*Enemy);
                if (bPackedFamily && bWasDefeated) { Enemy->RestoreEncounterHealth(0); }
                if (bTargeted && IsValid(Quest))
                {
                    // RestoreEncounterHealth also updates a linked quest object at runtime.
                    // An editor art/profile refresh preserves that object's current state.
                    Quest->SetActorTransform(QuestTransform,false,nullptr,ETeleportType::TeleportPhysics);
                    Quest->SetActorHiddenInGame(QuestHidden);Quest->SetActorEnableCollision(QuestCollision);
                }
                ++Placed;
            }
            Output.Logf(TEXT("Imported %d placed actors for %s (type %d)."), Placed, Creature.Name, Creature.Type);
            if (bTargeted) { continue; } // Targeted encounter refresh never edits generator records or pools.
            for (int32 Id = 0; Id < Source.Num(); ++Id)
            {
                const FGeneratorSource& Record = Source[Id];
                if (!HasType(Record))
                {
                    continue;
                }
                const FVector2D XY(Record.X, Record.Y);
                const int32 Sector = Actor.FindWadSector(XY);
                if (Sector == INDEX_NONE || Record.Interval <= 0 || Record.Random < 0 || (Record.Count <= 0 && Record.Count != -1)
                    || Record.Count > 40 || Record.MaxActive <= 0 || Record.MaxLike <= 0)
                {
                    return false;
                }
                FWadCreatureGenerator& Generator = Actor.CreatureGenerators.Add(Id);
                Generator.Sector = Sector;
                Generator.Interval = Record.Interval;
                Generator.RandomInterval = Record.Random;
                Generator.SourceType = Creature.Type;
                Generator.bInfinite = Record.Count == -1;
                Generator.SpawnXY = XY;
                Generator.MaxActive = FMath::Min(Record.MaxActive, Record.MaxLike);
                Generator.bStartsActive = Record.Active != 0;
                const FVector Position(XY, Actor.GetWalkingHeight(Sector) + Offset);
                const FRotator Rotation(0, Record.Angle * (360.0 / 65536.0), 0);
                // Unlimited generators reuse inactive or defeated actors. Live actors are never overwritten.
                const int32 PoolSize = Generator.bInfinite ? FMath::Max(40, Generator.MaxActive + 1) : Record.Count;
                for (int32 Index = 0; Index < PoolSize; ++Index)
                {
                    const FString Label = FString::Printf(TEXT("WAD Generator %d Creature %d"), Id, Index);
                    auto* Enemy = ImportTaggedActor<ANativeWadGuardian>(World, Position, Rotation, *Label);
                    if (!Enemy)
                    {
                        return false;
                    }
                    Enemy->SetActorLocationAndRotation(Position, Rotation);
                    Configure(*Enemy);
                    Enemy->SetSpawned(false);
                    Generator.Creatures.Add(Enemy);
                }
                Output.Logf(TEXT("Imported generator %d with %d %s releases (unlimited=%d, pool=%d)."),
                    Id, Record.Count, Creature.Name, Generator.bInfinite, PoolSize);
            }
        }
        if (bTargeted && !OnlyTypes.Contains(200)) { return true; } // Explicit pickup refresh can select the original dagger generator.
        for (int32 Id = 0; Id < Source.Num(); ++Id)
        {
            const FGeneratorSource& Record = Source[Id];
            if ((MapName.Equals(TEXT("L75"), ESearchCase::IgnoreCase) && Record.Type == NativeWadRules::FlyingPotion)
                || (MapName.Equals(TEXT("L301"), ESearchCase::IgnoreCase) && Record.Type == 200))
            {
                const FVector2D XY(Record.X, Record.Y);
                const int32 Sector = Actor.FindWadSector(XY);
                FIntPoint Size;
                UMaterialInterface* Material = SpriteMaterialFixed(Record.Type==200?TEXT("IronDagger"):TEXT("GeneratedFlyingPotion"), &Size);
                if (!Plane || !Material || !Actor.Sectors.IsValidIndex(Sector) || !Actor.Sectors[Sector].Floor
                    || Record.Count <= 0 || Record.Count > 40 || Record.Interval <= 0)
                {
                    Output.Logf(TEXT("Could not configure the flying potion generator %d."), Id);
                    return false;
                }
                FWadCreatureGenerator& Generator = Actor.CreatureGenerators.FindOrAdd(Id);
                Generator.Sector = Sector;
                Generator.Interval = Record.Interval;
                Generator.RandomInterval = Record.Random;
                Generator.SourceType = Record.Type;
                Generator.MaxActive = FMath::Min(Record.MaxActive, Record.MaxLike);
                Generator.bStartsActive = Record.Active != 0;
                Generator.Pickups.Reset();
                for (int32 Index = 0; Index < Record.Count; ++Index)
                {
                    const FVector Position = Actor.GetActorLocation() + FVector(XY, Actor.GetWalkingHeight(Sector) + Size.Y * 0.5);
                    const FString Label = FString::Printf(TEXT("WAD Generator %d Pickup %d"), Id, Index);
                    auto* Pickup = ImportTaggedActor<ANativeWadPickup>(World, Position, FRotator::ZeroRotator, *Label);
                    if (!Pickup)
                    {
                        return false;
                    }
                    Pickup->ConfigureAuthored(Plane, Material, Record.Type, FWadLevelCheckpoint::AuthoredItemsRevision,
                        Size, 0, true, nullptr);
                    Pickup->AttachToComponent(Actor.Sectors[Sector].Floor, FAttachmentTransformRules::KeepWorldTransform);
                    Pickup->SetAvailable(false);
                    Generator.Pickups.Add(Pickup);
                }
                Output.Logf(TEXT("Imported generator %d with %d flying potion releases."), Id, Record.Count);
            }
            if (!Actor.CreatureGenerators.Contains(Id))
            {
                Output.Logf(TEXT("Deferred original generator %d (thing type %d)."), Id, Source[Id].Type);
            }
        }
        return true;
    }

    bool InstallLateCampaignMap(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        const FString& WadPath, const FString& MapName, FOutputDevice& Output)
    {
        constexpr int32 UnavailableSounds[] = {3501};
        if (!InstallCampaignActivitiesFromMap(Actor, Map, WadPath, MapName, UnavailableSounds, Output)
            || !InstallCampaignCreatures(World, Actor, Map, WadPath, Output))
        {
            return false;
        }
        if (MapName == TEXT("L72"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::WandOfDisintegration, TEXT("WandOfDisintegration"), TEXT("L72 Wand of Disintegration"), Output);
        }
        if (MapName == TEXT("L61"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey8, TEXT("Key8"), TEXT("L61 Key 8"), Output);
        }
        if (MapName == TEXT("L40"))
        {
            return InstallQuestPickup(World, Actor, Map, NativeWadRules::Key4, TEXT("Key4"), TEXT("L40 Key 4"), Output)
                && InstallQuestPickup(World, Actor, Map, NativeWadRules::OrbOfDestruction, TEXT("OrbOfDestruction"), TEXT("L40 Orb of Destruction"), Output);
        }
        return true;
    }

    bool InstallWizardQuestDrop(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        bool bElymas, FOutputDevice& Output)
    {
        // L44 uses the extended type for the red variant of the orange wizard.
        const int32 CreatureType = bElymas ? 50158 : 1032;
        const TCHAR* Name = bElymas ? TEXT("Elymas") : TEXT("Exiguus");
        const int32 DropType = bElymas ? NativeWadRules::ElymasNotes : NativeWadRules::OrbOfTheUndead;
        const int32 Id = Map.Things.IndexOfByPredicate([CreatureType](const FWadThing& Thing)
        {
            return uint16(Thing.Type) == CreatureType;
        });
        if (!Map.Things.IsValidIndex(Id))
        {
            Output.Logf(TEXT("Could not find the authored %s Thing type %d."), Name, CreatureType);
            return false;
        }
        const FWadThing& Thing = Map.Things[Id];
        const FVector2D XY(Thing.X, Thing.Y);
        const int32 Sector = Actor.FindWadSector(XY);
        UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        FWadCreatureArtSet Art;if(!ResolveWadSpecialCreatureArt(bElymas,Art,Output)){return false;}
        FIntPoint Size;
        UMaterial* Standing=SpriteMaterialRequest(Art.Standing,&Size);
        UMaterial* Hurt=SpriteMaterialRequest(Art.Hurt);
        UMaterial* Downed=SpriteMaterialRequest(Art.Downed);
        UMaterial* Attacking=SpriteMaterialRequest(Art.Attacking);
        UMaterial* DropImage=bElymas?SpriteMaterialFixed(TEXT("ElymasNotes")):SpriteMaterialFixed(TEXT("OrbOfTheUndead"));
        UMaterial* Bolt=bElymas?SpriteMaterialRequest(Art.Bolt):nullptr;
        if (Sector == INDEX_NONE || !Plane || !Standing || !Hurt || !Downed || !Attacking || !DropImage || (bElymas && !Bolt))
        {
            Output.Logf(TEXT("Could not install %s's floor position, sprites, or quest drop."), Name);
            return false;
        }
        FWadEncounterProfile Profile;
        Profile.Name = Name;
        Profile.MaxHealth = 10000;
        Profile.RetreatHealth = bElymas ? 500 : 0;
        Profile.MeleeDamage = 400;
        Profile.MeleeDelayUpdates = 10;
        Profile.MeleeRange = 60.0f;
        Profile.BoltDamage = bElymas ? 1000 : 0;
        Profile.HomingMissileType = bElymas ? 4020 : 0;
        Profile.bResistsFire = bElymas;
        Profile.BoltRange = bElymas ? 5000 : 0;
        Profile.RangedDelayUpdates = bElymas ? 10 : 50;
        Profile.RegenPerUpdate = 0;
        Profile.CollisionRadius = 25.0f;
        Profile.CollisionHalfHeight = Size.Y * 0.5f;
        Profile.SpriteSize = FVector2D(Size);
        Profile.UpdateTicks = bElymas ? 8 : 7;
        Profile.WalkSpeed = 12 * TicksPerSecond / (Profile.UpdateTicks + (Profile.UpdateTicks >> 1));
        Profile.VisionHalfAngle = bElymas ? 90.f : 157.5f;
        const double Floor = Actor.GetWalkingHeight(Sector);
        ANativeWadGuardian* Wizard = ImportSliceThing<ANativeWadGuardian>(World, Map, Id,
            Floor + Profile.CollisionHalfHeight + 2.0, *FString::Printf(TEXT("WAD Creature %s"), Name));
        ANativeWadPickup* Drop = ImportTaggedActor<ANativeWadPickup>(World, FVector(XY, Floor + 12.0),
            FRotator::ZeroRotator, bElymas ? TEXT("WAD Elymas Notes Drop") : TEXT("WAD Exiguus Orb Drop"));
        if (!Wizard || !Drop)
        {
            return false;
        }
        Drop->Configure(Plane, DropImage, DropType);
        Wizard->Configure(Plane, Standing, Downed, Attacking, Hurt, Bolt, Profile);
        Wizard->SetDefeatPickup(Drop);
        if (!bElymas)
        {
            ANativeWadGuardian* Skeleton = nullptr;
            for (TActorIterator<ANativeWadGuardian> Enemy(&World); Enemy; ++Enemy)
            {
                if (Enemy->GetSourceType() == 1025 && !Enemy->IsHidden())
                {
                    Skeleton = *Enemy;
                    break;
                }
            }
            if (!Skeleton)
            {
                Output.Log(TEXT("Exiguus needs an imported Electric Skeleton to summon."));
                return false;
            }
            constexpr int32 ExiguusSummonGenerator = 1000;
            FWadCreatureGenerator& Generator = Actor.CreatureGenerators.FindOrAdd(ExiguusSummonGenerator);
            Generator.Summoner = Wizard;
            Generator.Sector = Sector;
            Generator.Interval = 5.0f;
            Generator.MaxActive = 50;
            Generator.SourceType = 1025;
            Generator.bStartsActive = true;
            for (int32 Index = 0; Index < Generator.MaxActive; ++Index)
            {
                const FString Label = FString::Printf(TEXT("WAD Exiguus Summon %d"), Index);
                auto* Minion = ImportTaggedActor<ANativeWadGuardian>(World, Wizard->GetActorLocation(), Wizard->GetActorRotation(), *Label);
                if (!Minion)
                {
                    return false;
                }
                Minion->ConfigureFrom(*Skeleton);
                Minion->SetSpawned(false);
                Generator.Creatures.Add(Minion);
            }
        }
        Output.Logf(TEXT("Imported %s from Thing %d in sector %d with quest drop %d."), Name, Id, Sector, DropType);
        return true;
    }

    bool InstallCampaignActivitiesFromMap(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        const FString& MapName, TConstArrayView<int32> UnavailableSounds, FOutputDevice& Output)
    {
        TArray<int32> Entries{0};
        for (const auto& Sector : Map.Sectors)
        {
            Entries.AddUnique(Sector.Type);
        }
        for (const auto& Line : Map.Lines)
        {
            Entries.AddUnique(Line.Special);
        }
        Entries.Sort();
        return InstallCampaignScript(Actor, Map, WadPath, MapName, Entries, UnavailableSounds, Output);
    }

    bool InstallScriptMissileArt(ANativeWadLevel& Actor, int32 Type, FOutputDevice& Output)
    {
        if (IsValid(Actor.ScriptMissileMaterials.FindRef(Type))) { return true; }
        FWadArtRequest Request;if(!ResolveWadScriptMissileArt(Type,Request)){return false;}
        UStaticMesh* Plane = Actor.ScriptMissileMesh ? Actor.ScriptMissileMesh.Get()
            : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        UMaterialInterface* Image=SpriteMaterialRequest(Request);
        if (!Plane || !Image)
        { Output.Logf(TEXT("Could not install original art for scripted missile %d."), Type); return false; }
        Actor.ScriptMissileMesh = Plane;
        Actor.ScriptMissileMaterials.Add(Type, Image);
        return true;
    }

    bool RefreshL41ColorFlash(ANativeWadLevel& Actor,const FDoomWadMapData& Map,FOutputDevice& Output)
    {
        const FString File=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S41.SRP");
        const int32 Entries[]={211}; TArray<FWadScriptActivity> Parsed;
        if (!ImportWadScriptActivities(File,Entries,Map.Sectors.Num(),Map.Sides.Num(),Parsed,Output)) { return false; }
        const auto* Source=Parsed.FindByPredicate([](const auto& A){return A.Id==211;});
        return Source && MergeWadColorFlashActivity(Actor.ImportedActivities,*Source,Output);
    }

    bool RefreshL41ScriptMissiles(ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        const FString Filename = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S41.SRP");
        const int32 Entries[] = {11, 20};
        TArray<FWadScriptActivity> Parsed;
        if (!ImportWadScriptActivities(Filename, Entries, Map.Sectors.Num(), Map.Sides.Num(), Parsed, Output)) { return false; }
        const auto NewType = [](const FWadScriptCommand& C)
        { return C.Operation == EWadScriptOperation::LaunchMissile && (C.Target == 4001 || C.Target == 4002 || C.Target == 4007 || C.Target == 4009); };
        const auto Retained = [&](const FWadScriptActivity& Activity)
        {
            TArray<FWadScriptCommand> Out;
            for (auto C : Activity.Commands) { if (!NewType(C)) { C.SourceOffset = INDEX_NONE; Out.Add(MoveTemp(C)); } }
            return Out;
        };
        // Validate before changing either saved activity: only the seven audited
        // source missile commands may be inserted. User-authored script edits are not replaced.
        for (int32 Id : Entries)
        {
            const auto* Old = Actor.ImportedActivities.FindByPredicate([Id](const auto& A) { return A.Id == Id; });
            const auto* New = Parsed.FindByPredicate([Id](const auto& A) { return A.Id == Id; });
            if (!Old || !New) { Output.Log(TEXT("L41 must retain both existing trap activities.")); return false; }
            const auto Before = Retained(*Old), After = Retained(*New);
            if (Before.Num() != After.Num()) { Output.Log(TEXT("L41 trap commands differ from their original retained layout.")); return false; }
            for (int32 Index = 0; Index < Before.Num(); ++Index)
            {
                if (!FWadScriptCommand::StaticStruct()->CompareScriptStruct(&Before[Index], &After[Index], 0))
                { Output.Log(TEXT("L41 trap refresh refuses to overwrite an authored command override.")); return false; }
            }
            const int32 Expected = Id == 11 ? 3 : 4;
            if (New->Commands.FilterByPredicate(NewType).Num() != Expected) { return false; }
        }
        for (const auto& Activity : Parsed)
        {
            if (Activity.Id != 11 && Activity.Id != 20) { continue; }
            for (const auto& Command : Activity.Commands)
            {
                if (Command.Operation == EWadScriptOperation::LaunchMissile
                    && !InstallScriptMissileArt(Actor, Command.Target, Output)) { return false; }
            }
        }
        Actor.Modify();
        for (const auto& Activity : Parsed)
        {
            if (Activity.Id == 11 || Activity.Id == 20)
            { *Actor.ImportedActivities.FindByPredicate([&](const auto& A) { return A.Id == Activity.Id; }) = Activity; }
        }
        Output.Log(TEXT("Restored seven original L41 script missiles in activities11/20; all script state, callbacks, other activities, sounds and existing valid art retained."));
        return !bAssetError;
    }

    bool InstallCampaignScript(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        const FString& MapName, TConstArrayView<int32> Entries, TConstArrayView<int32> UnavailableSounds, FOutputDevice& Output)
    {
        const FString ScriptName = TEXT("S") + MapName.Mid(1) + TEXT(".SRP");
        if (!InstallActivities(Actor, Map, WadPath, *ScriptName, Entries, Output, UnavailableSounds))
        {
            return false;
        }
        Actor.ActivityWallMaterials.Reset();
        Actor.ActivityJournalPages.Reset();
        auto& OpaqueParent = Parents[uint8(EWadWallBlend::Opaque)];
        if (!OpaqueParent)
        {
            OpaqueParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AAReview/M_AANativeOpaque.M_AANativeOpaque"));
        }
        const auto InstallWallTexture = [&](int32 Side, const FString& Name)
        {
            if (!OpaqueParent || !Actor.FindActivitySideBand(Side) || !Texture(Name))
            {
                Output.Logf(TEXT("Could not install texture %s for scripted sidedef %d."), *Name, Side);
                return false;
            }
            Actor.ActivityWallMaterials.Add(FName(*Name), Material(Name, EWadWallBlend::Opaque));
            return true;
        };
        for (FWadScriptActivity& Activity : Actor.ImportedActivities)
        {
            for (FWadScriptCommand& Command : Activity.Commands)
            {
                if (Command.Operation == EWadScriptOperation::SetSwitch || Command.Operation == EWadScriptOperation::ChangeSideTexture)
                {
                    Command.Operation = EWadScriptOperation::ChangeSideTexture;
                    if (!InstallWallTexture(Command.Target, Command.Text))
                    {
                        return false;
                    }
                }
                else if (Command.Operation == EWadScriptOperation::ToggleWallSwitch)
                {
                    if (!InstallWallTexture(Command.Target, Command.Text)
                        || !InstallWallTexture(Command.Target, Command.SwitchDownTexture))
                    {
                        return false;
                    }
                }
                else if (Command.Operation == EWadScriptOperation::LaunchMissile && !IsValid(Actor.ScriptMissileMaterials.FindRef(Command.Target)))
                {
                    if (!InstallScriptMissileArt(Actor, Command.Target, Output)) { return false; }
                }
                else if (Command.Operation == EWadScriptOperation::AddJournalPage)
                {
                    const FString Name = FString::Printf(TEXT("NOTE%04d"), Command.Target);
                    FIntPoint Size;
                    TArray<FColor> Pixels;
                    UTexture2D* Page = LoadWadInterfacePicture(TEXT("UI/NOTES/") + Name, Size, Pixels)
                        ? SaveInterfaceTexture(*this, TEXT("Journal"), Name, Size, Pixels) : nullptr;
                    if (!Page)
                    {
                        Output.Logf(TEXT("Could not import the original journal page %s."), *Name);
                        return false;
                    }
                    Actor.ActivityJournalPages.Add(Command.Target, Page);
                }
            }
        }
        return !bAssetError;
    }

    static bool InstallL531Script(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 201};
        return InstallActivities(Actor, Map, WadPath, TEXT("S531.SRP"), EntryActivities, Output);
    }

    bool InstallL31Script(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 1, 2, 3, 4, 5, 200, 201};
        return InstallActivities(Actor, Map, WadPath, TEXT("S31.SRP"), EntryActivities, Output)
            && InstallPuzzleSwitch(Actor, 1159, Output);
    }

    bool InstallL22Script(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 1, 2, 3, 4, 5, 6, 7};
        if (!InstallActivities(Actor, Map, WadPath, TEXT("S22.SRP"), EntryActivities, Output)
            || !InstallPuzzleSwitch(Actor, 1132, Output))
        {
            return false;
        }
        Actor.ScriptMissileMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        UMaterial* Dart = SpriteMaterialFixed(TEXT("MagicDart"));
        UMaterial* Paralysis = SpriteMaterialFixed(TEXT("ParalyzeMissile"));
        if (!Actor.ScriptMissileMesh || !Dart || !Paralysis)
        {
            Output.Log(TEXT("Could not install the L22 trap projectile art."));
            return false;
        }
        Actor.ScriptMissileMaterials.Add(4011, Dart);
        Actor.ScriptMissileMaterials.Add(4016, Paralysis);
        return !bAssetError;
    }

    bool InstallL25Script(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 1, 2, 10, 11, 12, 13};
        TArray<FAAWadNativeDoor> Doors;
        if (!InstallActivities(Actor, Map, WadPath, TEXT("S25.SRP"), EntryActivities, Output)
            || !BuildDoors(Map, Doors, Output))
        {
            return false;
        }
        const FString GeneratorPath = FPaths::ChangeExtension(WadPath, TEXT("GEN"));
        TArray<FString> GeneratorLines;
        if (!FFileHelper::LoadFileToStringArray(GeneratorLines, *GeneratorPath))
        {
            return false;
        }
        GeneratorLines.RemoveAll([](const FString& Line) { return !Line.StartsWith(TEXT("G ")); });
        TArray<FString> Fields;
        if (GeneratorLines.Num() == 1)
        {
            GeneratorLines[0].ParseIntoArrayWS(Fields);
        }
        if (Fields.Num() != 11 || FCString::Atoi(*Fields[1]) != NativeWadRules::ChurchKey
            || FCString::Atoi(*Fields[6]) != 0 || FCString::Atoi(*Fields[9]) != 0 || FCString::Atoi(*Fields[10]) != 1)
        {
            Output.Log(TEXT("L25 needs its original inactive, one-shot key generator."));
            return false;
        }
        const FVector2D XY(FCString::Atoi(*Fields[2]), FCString::Atoi(*Fields[3]));
        const int32 Sector = Actor.FindWadSector(XY);
        const float Delay = float(FCString::Atoi(*Fields[5]));
        if (!Map.Sectors.IsValidIndex(Sector) || Delay <= 0 || !Doors.ContainsByPredicate(
            [](const FAAWadNativeDoor& Door) { return Door.RequiredItem == NativeWadRules::ChurchKey; }))
        {
            return false;
        }
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Image = SpriteMaterialFixed(TEXT("ChurchKey"));
        if (!Plane || !Image)
        {
            return false;
        }
        const FName Tag(TEXT("L25 Key Generator 0"));
        ANativeWadPickup* Key = nullptr;
        for (TActorIterator<ANativeWadPickup> Item(&World); Item; ++Item)
        {
            if (Item->ActorHasTag(Tag))
            {
                Key = *Item;
                Key->Modify();
                break;
            }
        }
        if (!Key)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const double Yaw = FCString::Atoi(*Fields[4]) * (360.0 / 65536.0);
            Key = World.SpawnActor<ANativeWadPickup>(FVector(XY, Map.Sectors[Sector].FloorHeight + 12.0),
                FRotator(0, Yaw, 0), Params);
            if (!Key)
            {
                return false;
            }
            Key->Tags.Add(Tag);
            Key->SetActorLabel(Tag.ToString());
        }
        Key->Configure(Plane, Image, NativeWadRules::ChurchKey);
        Key->SetAvailable(false);
        Actor.PickupGenerators.Reset();
        Actor.PickupGenerators.Add(0, {Key, Delay});
        Actor.Doors = MoveTemp(Doors);
        Output.Logf(TEXT("Imported L25 generator 0 and its required-item door. Key at %s, delay %.0fs."), *XY.ToString(), Delay);
        return !bAssetError;
    }

    bool InstallL20Script(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
        if (!InstallActivities(Actor, Map, WadPath, TEXT("S20.SRP"), EntryActivities, Output)
            || !InstallPuzzleSwitch(Actor, 791, Output))
        {
            return false;
        }
        Actor.ScriptMissileMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        UMaterial* Bolt = SpriteMaterialFixed(TEXT("ChurchPiercingBolt"));
        if (!Actor.ScriptMissileMesh || !Bolt)
        {
            return false;
        }
        Actor.ScriptMissileMaterials.Add(NativeWadRules::PiercingCrossbowBolt, Bolt);
        return !bAssetError;
    }

    bool InstallL60Script(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        constexpr int32 EntryActivities[] = {0, 1, 3, 4, 5, 6, 7, 8, 21, 200, 201, 202};
        if (!InstallActivities(Actor, Map, WadPath, TEXT("S60.SRP"), EntryActivities, Output))
        {
            return false;
        }
        Actor.ScriptObjects.Reset();
        for (const FWadScriptActivity& Activity : Actor.ImportedActivities)
        {
            for (const FWadScriptCommand& Command : Activity.Commands)
            {
                if (Command.Operation == EWadScriptOperation::ActivateGenerator && !Actor.CreatureGenerators.Contains(Command.Target))
                {
                    return false;
                }
                if ((Command.Operation != EWadScriptOperation::ReadObjectAngle && Command.Operation != EWadScriptOperation::SetObjectAngle)
                    || Actor.ScriptObjects.Contains(Command.Target))
                {
                    continue;
                }
                // Source object IDs are the 1-based Thing indices, including player starts.
                const int32 ThingId = Command.Target - 1;
                if (!Map.Things.IsValidIndex(ThingId) || Map.Things[ThingId].Type != 151)
                {
                    return false;
                }
                const FName Tag(*FString::Printf(TEXT("WAD Scenery Thing %d"), ThingId));
                for (TActorIterator<ANativeWadScenery> Statue(&World); Statue; ++Statue)
                {
                    if (Statue->ActorHasTag(Tag))
                    {
                        Actor.ScriptObjects.Add(Command.Target, *Statue);
                        break;
                    }
                }
                if (!Actor.ScriptObjects.Contains(Command.Target))
                {
                    return false;
                }
            }
        }
        if (Actor.ScriptObjects.Num() != 5)
        {
            return false;
        }
        return InstallQuestPickup(World, Actor, Map, NativeWadRules::AndrewNecklace, TEXT("AndrewNecklace"), TEXT("L60 Necklace of Andrew"), Output, FWadLevelCheckpoint::AndrewNecklaceRevision);
    }

    bool ImportSceneryDefinition(const FString& Resource, FWadSceneryDefinition& Definition)
    {
        const FString Directory = FPaths::ProjectDir() /
            TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS") / Resource;
        const FString ObjectName = Resource == TEXT("DEAD01") ? TEXT("DEAD") : Resource;
        TArray<FString> Lines;
        const FString DefinitionPath = Directory / (ObjectName + TEXT(".INF"));
        if (!FFileHelper::LoadFileToStringArray(Lines, *DefinitionPath))
        {
            return false;
        }
        TArray<int32> Values;
        for (const FString& Line : Lines)
        {
            const int32 Comment = Line.Find(TEXT(";"));
            const FString Number = (Comment == INDEX_NONE ? Line : Line.Left(Comment)).TrimStartAndEnd();
            if (!Number.IsEmpty())
            {
                int32 Value;
                if (!FDefaultValueHelper::ParseInt(Number, Value))
                {
                    return false;
                }
                Values.Add(Value);
            }
        }

        // INF stores the object header, first stance, frame headers, then the picture IDs for those frames.
        constexpr int32 StanceStart = 8;
        constexpr int32 FrameStart = 12;
        constexpr int32 FrameFields = 4;
        if (Values.Num() < FrameStart || Values[0] != 1 || Values[1] < 0 || Values[StanceStart] < 1
            || Values[StanceStart] > (Values.Num() - FrameStart) / FrameFields
            || Values[StanceStart + 1] < 0 || Values[StanceStart + 2] < 0 || Values[StanceStart + 2] > 2)
        {
            return false;
        }
        constexpr int32 Passable = 0x0001;
        constexpr int32 FullyPassable = 0x2000;
        constexpr int32 DoNotSink = 0x0100;
        constexpr int32 StickToCeiling = 0x0200;
        constexpr int32 Raised = 0x0400;
        Definition.Radius = Values[1];
        Definition.SourceAttributes = uint16(Values[2]);
        Definition.SourceMoveAttributes = uint16(Values[7]);
        Definition.bPassable = (Values[2] & (Passable | FullyPassable)) != 0 || Definition.Radius == 0;
        Definition.bStaysAboveLiquid = (Values[7] & DoNotSink) != 0;
        Definition.bHanging = (Values[7] & StickToCeiling) != 0;
        Definition.bRaised = (Values[7] & Raised) != 0;
        Definition.FrameTicks = Values[StanceStart + 1];
        Definition.AnimationType = Values[StanceStart + 2];
        const int32 Frames = Values[StanceStart];
        int32 PictureIndex = FrameStart + FrameFields * Frames;

        const FString FileListPath = Directory / (ObjectName + TEXT(".FL"));
        if (!FFileHelper::LoadFileToStringArray(Lines, *FileListPath))
        {
            return false;
        }
        TMap<int32, FString> PictureFiles;
        for (const FString& Line : Lines)
        {
            TArray<FString> Words;
            Line.ParseIntoArrayWS(Words);
            if (Words.Num() >= 2 && FPaths::GetExtension(Words[0]).Equals(TEXT("CPC"), ESearchCase::IgnoreCase)
                && Words[1].IsNumeric())
            {
                PictureFiles.Add(FCString::Atoi(*Words[1]), Words[0].ToUpper());
            }
        }

        TMap<int32, FWadSceneryView> Pictures;
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            const int32 AngleCount = Values[FrameStart + FrameFields * Frame];
            if ((AngleCount != 1 && AngleCount != 4 && AngleCount != 8)
                || Values.Num() - PictureIndex < AngleCount)
            {
                return false;
            }
            FWadSceneryFrame& Result = Definition.Frames.AddDefaulted_GetRef();
            for (int32 View = 0; View < AngleCount; ++View)
            {
                const int32 SignedId = Values[PictureIndex++];
                if (SignedId == MIN_int32)
                {
                    return false;
                }
                const int32 PictureId = FMath::Abs(SignedId);
                if (!Pictures.Contains(PictureId))
                {
                    const FString* PictureFile = PictureFiles.Find(PictureId);
                    if (!PictureFile)
                    {
                        return false;
                    }
                    FWadSceneryView NewPicture;
                    NewPicture.Material = SpriteMaterial(FString::Printf(TEXT("Scenery_%s_%d"), *Resource, PictureId),
                        Resource / *PictureFile, &NewPicture.Size);
                    if (!NewPicture.Material)
                    {
                        return false;
                    }
                    if((Resource==TEXT("FIRE")||Resource==TEXT("GAS")||Resource==TEXT("ELMARK"))&&(Values[2]&0x0100))
                    {
                        bool Changed=false;auto* Material=Cast<UMaterial>(NewPicture.Material);
                        if(!Material||!ConfigureNativeWadEffectTranslucency(*Material,Changed)){return false;}
                    }
                    Pictures.Add(PictureId, NewPicture);
                }
                FWadSceneryView& ResultView = Result.Views.Add_GetRef(Pictures.FindChecked(PictureId));
                ResultView.bMirrored = SignedId < 0;
            }
        }
        return true;
    }

    static int32 FindSceneryWallSector(const FDoomWadMapData& Map, const FVector2D& Point)
    {
        int32 Sector = INDEX_NONE;
        for (const FWadLineDef& Line : Map.Lines)
        {
            const int32 Front = Map.GetSectorForSide(Line.Side[0]);
            const int32 Back = Map.GetSectorForSide(Line.Side[1]);
            if ((Front == INDEX_NONE) == (Back == INDEX_NONE)
                || !Map.Vertices.IsValidIndex(Line.From) || !Map.Vertices.IsValidIndex(Line.To))
            {
                continue;
            }
            const FWadVertex& Start = Map.Vertices[Line.From];
            const FWadVertex& End = Map.Vertices[Line.To];
            const FVector2D Edge(End.X - Start.X, End.Y - Start.Y);
            const FVector2D Offset = Point - FVector2D(Start.X, Start.Y);
            const double Along = FVector2D::DotProduct(Edge, Offset);
            if (Edge.IsZero() || Along < 0 || Along > Edge.SizeSquared() || FVector2D::CrossProduct(Edge, Offset) != 0)
            {
                continue;
            }
            const int32 WallSector = Front != INDEX_NONE ? Front : Back;
            if (Sector != INDEX_NONE && Sector != WallSector)
            {
                return INDEX_NONE;
            }
            Sector = WallSector;
        }
        return Sector;
    }

    bool InstallOrdinaryScenery(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output, const FString& SourceWadPath)
    {
        Actor.InitializeTopology();
        TMap<int32, FString> Resources;
        FString Error;
        if (!NativeWadScenerySource::LoadOrdinaryCatalog(Resources, Error)) { Output.Log(*Error); return false; }
        struct FPlacement { int32 Id, Sector; ANativeWadScenery* Existing; };
        TArray<FPlacement> Placements;
        TMap<int32, FWadScenerySource> Sources;
        TSet<int32> Unsupported;
        // Preflight every source definition/sector/identity before creating an asset or actor.
        for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
        {
            const auto& Thing = Map.Things[Id];
            const FString* Resource = Resources.Find(Thing.Type);
            if (!Resource) { continue; }
            if (!Sources.Contains(Thing.Type) && !Unsupported.Contains(Thing.Type))
            {
                FWadScenerySource Source;
                if (!NativeWadScenerySource::Load(*Resource, Source, Error))
                {
                    Output.Logf(TEXT("Unsupported ordinary scenery exact type%d (%s): %s; left untouched."), Thing.Type, **Resource, *Error);
                    Unsupported.Add(Thing.Type);
                }
                else { Sources.Add(Thing.Type, MoveTemp(Source)); }
            }
            if (Unsupported.Contains(Thing.Type)) { continue; }
            int32 Sector = Actor.FindWadSector(FVector2D(Thing.X, Thing.Y));
            if (Sector == INDEX_NONE) { Sector = FindSceneryWallSector(Map, FVector2D(Thing.X, Thing.Y)); }
            if (!Map.Sectors.IsValidIndex(Sector))
            {
                bool bFallback = false;
                if (!NativeWadScenerySource::ResolveMountSector(SourceWadPath, FIntPoint(Thing.X, Thing.Y), Sector, bFallback, Error)
                    || !Map.Sectors.IsValidIndex(Sector))
                { Output.Logf(TEXT("Ordinary scenery Thing%d type%d has no safe source mount: %s"), Id, Thing.Type, *Error); return false; }
                Output.Logf(TEXT("Ordinary scenery Thing%d retains authored XY(%d,%d) outside native footprints using original %s sector%d."),
                    Id, Thing.X, Thing.Y, bFallback ? TEXT("invalid-lookup setup fallback") : TEXT("BLOCKMAP lookup"), Sector);
            }
            const FName Tag(*FString::Printf(TEXT("WAD Scenery Thing %d"), Id));
            ANativeWadScenery* Existing = nullptr;
            for (TActorIterator<AActor> Other(&World); Other; ++Other)
            {
                auto* Prop = Cast<ANativeWadScenery>(*Other);
                if (!Other->ActorHasTag(Tag) && !(Prop && Prop->GetSourceThingId() == Id)) { continue; }
                if (!Prop || Existing || !Prop->ActorHasTag(Tag) || Prop->GetSourceThingId() != Id
                    || (Prop->GetSourceType() != 0 && Prop->GetSourceType() != Thing.Type))
                { Output.Logf(TEXT("Ambiguous existing ordinary scenery identity for Thing%d; no writes performed."), Id); return false; }
                Existing = Prop;
            }
            Placements.Add({Id, Sector, Existing});
        }
        UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (!Plane) { return false; }
        TMap<int32, FWadSceneryDefinition> Definitions;
        for (const auto& [Type, Source] : Sources)
        {
            const FString& Resource = Resources.FindChecked(Type);
            auto& Definition = Definitions.Add(Type);
            Definition.Radius = Source.Radius; Definition.SourceAttributes = Source.Attributes;
            Definition.SourceMoveAttributes = Source.MoveAttributes;
            Definition.bPassable = (Source.Attributes & (0x0001 | 0x2000)) != 0 || Source.Radius == 0;
            Definition.bStaysAboveLiquid = (Source.MoveAttributes & 0x0100) != 0;
            Definition.bHanging = (Source.MoveAttributes & 0x0200) != 0;
            Definition.bRaised = (Source.MoveAttributes & 0x0400) != 0;
            Definition.FrameTicks = Source.FrameTicks; Definition.AnimationType = Source.AnimationType;
            TMap<int32, FWadSceneryView> Pictures;
            for (const auto& Frame : Source.Frames)
            {
                auto& Imported = Definition.Frames.AddDefaulted_GetRef();
                for (const int32 SignedId : Frame.Pictures)
                {
                    const int32 Id = FMath::Abs(SignedId);
                    if (!Pictures.Contains(Id))
                    {
                        FWadSceneryView View;
                        const FString Name = FString::Printf(TEXT("Scenery_%s_%d"), *Resource, Id);
                        const FString ExistingPath = AssetRoot / TEXT("Things") / (TEXT("M_") + Name);
                        // A scenery refresh must not rewrite an existing valid material/texture asset.
                        if (FPackageName::DoesPackageExist(ExistingPath))
                        { View.Material = LoadObject<UMaterialInterface>(nullptr, *(ExistingPath + TEXT(".M_") + Name)); }
                        if (View.Material)
                        {
                            TArray<FColor> Pixels;
                            if (!LoadWadSprite(Resource / Source.PictureFiles.FindChecked(Id), View.Size, Pixels)) { return false; }
                        }
                        else { View.Material = SpriteMaterial(Name, Resource / Source.PictureFiles.FindChecked(Id), &View.Size); }
                        if (!View.Material || View.Size.X <= 0 || View.Size.Y <= 0) { return false; }
                        if(Type==834)
                        {
                            bool Changed=false;auto* Material=Cast<UMaterial>(View.Material);
                            if(!Material||!ConfigureNativeWadEffectTranslucency(*Material,Changed)){return false;}
                            if(Changed){QueueSave(*Material);}
                        }
                        Pictures.Add(Id, View);
                    }
                    auto& View = Imported.Views.Add_GetRef(Pictures.FindChecked(Id));
                    View.bMirrored = SignedId < 0;
                }
            }
        }
        int32 Created = 0;
        for (const auto& Placement : Placements)
        {
            const auto& Thing = Map.Things[Placement.Id];
            const FString Tag = FString::Printf(TEXT("WAD Scenery Thing %d"), Placement.Id);
            auto* Scenery = Placement.Existing ? Placement.Existing
                : ImportSliceThing<ANativeWadScenery>(World, Map, Placement.Id, 0.0, *Tag);
            if (!Scenery) { return false; }
            Scenery->Modify();
            Scenery->Configure(Actor, Plane, Definitions.FindChecked(Thing.Type), Placement.Sector, Placement.Id,
                Placement.Existing != nullptr, Thing.Type);
            Created += Placement.Existing == nullptr;
        }
        Output.Logf(TEXT("Ordinary scenery: %d exact source placements (%d created, %d retained); %d unsupported full types explicitly left untouched."),
            Placements.Num(), Created, Placements.Num() - Created, Unsupported.Num());
        return !bAssetError;
    }

    bool InstallSourceLightMetadata(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map,
        const FString& WadPath, FOutputDevice& Output, bool bPreflightOnly=false)
    {
        FString Error;
        const auto Old=Actor.GetSourceLightingMetadata();
        if(Old.Version!=0&&!NativeWadLightRules::Validate(Old,Error))
        {Output.Logf(TEXT("Existing source-light metadata is ambiguous: %s"),*Error);return false;}
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*WadPath)){Output.Log(TEXT("Original lighting MAP is unavailable."));return false;}
        TMap<int32,FVector2D> Centers;TMap<int32,ANativeWadScenery*> Bindings;
        // A prop's editor XY override owns its actual center. Preserve every
        // actor/tag/transform/material/pickup; only record its current local XY.
        for(int32 Id=0;Id<Map.Things.Num();++Id)
        {
            const int32 Type=uint16(Map.Things[Id].Type);
            if(!NativeWadLightRules::IsIlluminatingType(Type)){continue;}
            const FName Tag(*FString::Printf(TEXT("WAD Scenery Thing %d"),Id));
            ANativeWadScenery* Found=nullptr;
            for(TActorIterator<AActor> Other(&World);Other;++Other)
            {
                auto* Prop=Cast<ANativeWadScenery>(*Other);
                if(!Other->ActorHasTag(Tag)&&!(Prop&&Prop->GetSourceThingId()==Id)){continue;}
                if(!Prop||Found||!Prop->ActorHasTag(Tag)||Prop->GetSourceThingId()!=Id
                    ||(Prop->GetSourceType()!=0&&Prop->GetSourceType()!=Type))
                {Output.Logf(TEXT("Ambiguous source illumination actor/tag/ThingID %d; no metadata writes."),Id);return false;}
                Found=Prop;
            }
            if(Found)
            {
                const FVector Local=Actor.GetActorTransform().InverseTransformPosition(Found->GetActorLocation());
                Centers.Add(Id,FVector2D(Local.X,Local.Y));Bindings.Add(Id,Found);
            }
        }
        FWadSourceLightingMetadata Metadata;
        if(!BuildWadSourceLighting(Map,Bytes,FPaths::GetBaseFilename(WadPath).ToUpper(),Centers,Metadata,Error))
        {Output.Logf(TEXT("Source lighting preflight failed before writes: %s"),*Error);return false;}
        int32 Markers=0,Props=0,Glows=0;
        for(auto& Owner:Metadata.Illuminators)
        {Owner.BoundActor=Bindings.FindRef(Owner.ThingId);Markers+=Owner.SourceType==924;Props+=Owner.SourceType!=924;}
        for(const auto& D:Metadata.Directives){Glows+=D.MarkerType==1526;}
        if(!bPreflightOnly&&!Actor.InstallSourceLightingMetadata(Metadata,Error)){Output.Log(*Error);return false;}
        Output.Logf(TEXT("%s source lighting metadata: %d invisible924 markers, %d prop owners (%d bound existing actors), %d raw glow markers, %d effective animations. %d unaddressable flagged edges excluded explicitly. Runtime feedback enabled%d (unchanged); no rendering/component/actor mutations."),
            bPreflightOnly?TEXT("Preflight validated without writes"):TEXT("Recorded"),Markers,Props,Bindings.Num(),Glows,Metadata.Animations.Num(),Metadata.UnaddressableTwoSidedLines.Num(),Actor.IsSourceLightFeedbackEnabled());
        return true;
    }

    bool InstallScenery(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, bool bRetreat, FOutputDevice& Output)
    {
        // These are fixed scenery types from OBJS.FL. Pickup, encounter and script types have their own importers.
        const auto& Resources = NativeWadScenerySource::GetLegacyBaseResources();
        const auto& RetreatResources = NativeWadScenerySource::GetLegacyRetreatResources();
        UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (!Plane)
        {
            return false;
        }
        TMap<int32, FWadSceneryDefinition> Definitions;
        int32 Count = 0;
        int32 PassableCount = 0;
        for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
        {
            const FWadThing& Thing = Map.Things[Id];
            const FString* Resource = Resources.Find(Thing.Type);
            if (!Resource && bRetreat)
            {
                Resource = RetreatResources.Find(Thing.Type);
            }
            if (!Resource || !FPaths::FileExists(FPaths::ProjectDir() /
                FString::Printf(TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/INVDESC/DES%05d.TXT"), uint16(Thing.Type))))
            {
                // Ordinary OBJS scenery is handled by the general source pass below.
                // Preserve this legacy path only for its attached inventory-decoration actors.
                continue;
            }
            const FVector2D Position(Thing.X, Thing.Y);
            int32 Sector = Actor.FindWadSector(Position);
            if (Sector == INDEX_NONE)
            {
                Sector = FindSceneryWallSector(Map, Position);
                if (Sector != INDEX_NONE)
                {
                    Output.Logf(TEXT("Scenery Thing %d keeps its authored position on the wall of sector %d."), Id, Sector);
                }
            }
            if (!Map.Sectors.IsValidIndex(Sector))
            {
                Output.Logf(TEXT("Scenery thing %d (%s) falls outside the authored floor."), Id, **Resource);
                return false;
            }
            if (!Definitions.Contains(Thing.Type) && !ImportSceneryDefinition(*Resource, Definitions.Add(Thing.Type)))
            {
                Output.Logf(TEXT("Could not import scenery thing %d (%s) from its original object definition."), Id, **Resource);
                return false;
            }
            const FString Tag = FString::Printf(TEXT("WAD Scenery Thing %d"), Id);
            ANativeWadScenery* Scenery = ImportSliceThing<ANativeWadScenery>(World, Map, Id, 0.0, *Tag);
            if (!Scenery)
            {
                return false;
            }
            Scenery->SetActorLocationAndRotation(FVector(Thing.X, Thing.Y, 0.0), FRotator(0, Thing.Angle * 45.0, 0));
            const FWadSceneryDefinition& Definition = Definitions.FindChecked(Thing.Type);
            Scenery->Configure(Actor, Plane, Definition, Sector, Id);
            ++Count;
            PassableCount += Definition.bPassable ? 1 : 0;
        }
        Output.Logf(TEXT("Imported %d authored scenery placements (%d solid, %d passable)."), Count, Count - PassableCount, PassableCount);
        return !bAssetError;
    }

    static int32 RebindShieldFrame(UWorld& World, UMaterialInterface& Old, UMaterialInterface& New, TArray<FString>* ComponentBindings=nullptr)
    {
        if (&Old==&New) { return 0; }
        const auto Shield=[](int32 Type)
        { switch (Type) { case 712:case 4808:case 8904:case 13000:case 21192:case 25288:case 29384:case 33480:case 37576:case 41672:case 45768:return true;default:return false; } };
        int32 Changes=0;
        for (TActorIterator<ANativeWadPickup> Pickup(&World);Pickup;++Pickup)
        {
            if (!Shield(Pickup->GetItemType()) || Pickup->Sprite->GetMaterial(0)!=&Old) { continue; }
            Pickup->Modify();Pickup->Sprite->Modify();Pickup->Sprite->SetMaterial(0,&New);++Changes;
            if (ComponentBindings) { ComponentBindings->Add(Pickup->Sprite->GetPathName()); }
        }
        for (TActorIterator<ANativeWadScenery> Scenery(&World);Scenery;++Scenery)
        {
            if (!IsValid(Scenery->GetPickup()) || !Shield(Scenery->GetPickup()->GetItemType())) { continue; }
            bool Changed=false;
            for (auto& Frame:Scenery->Definition.Frames) { for (auto& View:Frame.Views)
            { if (View.Material==&Old) { if (!Changed) { Scenery->Modify();Changed=true; }View.Material=&New;++Changes; } } }
            if (Scenery->Sprite->GetMaterial(0)==&Old)
            { Scenery->Modify();Scenery->Sprite->Modify();Scenery->Sprite->SetMaterial(0,&New);++Changes;
              if (ComponentBindings) { ComponentBindings->Add(Scenery->Sprite->GetPathName()); } }
        }
        return Changes;
    }

    static void InitializeEncounterTopology(ANativeWadLevel& Actor)
    {
        // The importer is the level's friend; private cache access stays here.
        Actor.InitializeTopology();
    }

    static int32 RebindItemPalette(UWorld& World,int32 Type,UMaterialInterface* New,
        TFunctionRef<bool(UMaterialInterface*)> Original,bool Apply,TArray<FString>& Components)
    {
        int32 Count=0;
        const auto Bind=[&](UStaticMeshComponent* Sprite)
        {if(Sprite&&Original(Sprite->GetMaterial(0))){++Count;Components.Add(Sprite->GetPathName());if(Apply){Sprite->Modify();Sprite->SetMaterial(0,New);}}};
        for(TActorIterator<ANativeWadPickup> P(&World);P;++P)
        {if(P->GetItemType()==Type){Bind(P->Sprite);}}
        for(TActorIterator<ANativeWadScenery> S(&World);S;++S)
        {
            if(!S->GetPickup()||S->GetPickup()->GetItemType()!=Type){continue;}Bind(S->Sprite);
            for(auto& F:S->Definition.Frames){for(auto& V:F.Views)
            {if(Original(V.Material)){++Count;if(Apply){S->Modify();V.Material=New;}}}}
        }
        return Count;
    }

    bool InstallRetreatEncounters(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output, int32 OnlyType = 0, bool bL151 = false)
    {
        // Editor/inactive saved maps have not built the transient footprint cache.
        Actor.InitializeTopology();
        const auto Creatures=GetWadRetreatCreatureSources();
        for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
        {
            if (Map.Things[Id].Type != 1033) { continue; }
            const FName Tag(*FString::Printf(TEXT("WAD Creature Thing %d"), Id));
            int32 Matches = 0;
            for (TActorIterator<ANativeWadGuardian> Enemy(&World); Enemy; ++Enemy)
            { Matches += Enemy->ActorHasTag(Tag) ? 1 : 0; }
            if (Matches > 1)
            { Output.Logf(TEXT("Ambiguous Skeleton Knight source Thing %d: %d existing tagged actors."), Id, Matches); return false; }
        }
        UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (!Plane)
        {
            return false;
        }
        for (const FWadRetreatCreatureSource& Creature : Creatures)
        {
            if (OnlyType && Creature.Type != OnlyType) { continue; }
            if (!Map.Things.ContainsByPredicate([&Creature](const FWadThing& Thing) { return Thing.Type == Creature.Type; }))
            {
                continue;
            }
            FWadCreatureArtSet Art;if(!ResolveWadRetreatCreatureArt(Creature,Art,Output)){return false;}
            FIntPoint Size;
            auto* Standing=SpriteMaterialRequest(Art.Standing,&Size);
            auto* Hurt=SpriteMaterialRequest(Art.Hurt);
            auto* Downed=SpriteMaterialRequest(Art.Downed);
            auto* Attacking=SpriteMaterialRequest(Art.Attacking);
            auto* Dart=Creature.MaxDartRange?SpriteMaterialRequest(Art.Bolt):nullptr;
            if (!Standing || !Hurt || !Downed || !Attacking || (Creature.MaxDartRange && !Dart))
            {
                return false;
            }
            FWadEncounterProfile Profile;
            Profile.Name = Creature.Name;
            Profile.SourceType = Creature.Type;
            Profile.MaxHealth = Creature.Health;
            Profile.RetreatHealth = Creature.RetreatHealth;
            Profile.MeleeDamage = Creature.MeleeDamage;
            Profile.MeleeDelayUpdates = 10;
            Profile.BoltDamage = Dart ? 100 : 0;
            Profile.MinBoltRange = Creature.MinDartRange;
            Profile.BoltRange = Creature.MaxDartRange;
            Profile.RangedDelayUpdates = Creature.DartDelay;
            Profile.CollisionRadius = Creature.Radius;
            Profile.CollisionHalfHeight = Size.Y * 0.5f;
            Profile.SpriteSize = FVector2D(Size);
            Profile.MeleeRange = Creature.MeleeRange;
            Profile.UpdateTicks = Creature.UpdateTicks;
            Profile.WalkSpeed = Creature.Step * TicksPerSecond / (Creature.UpdateTicks + (Creature.UpdateTicks >> 1));
            Profile.VisionHalfAngle = Creature.Vision * 0.5f;
            if (Creature.Type == 1033)
            {
                Profile.SourceType = Creature.Type;
                Profile.ApplySourceRules();
            }
            int32 Count = 0;
            for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
            {
                const FWadThing& Thing = Map.Things[Id];
                if (Thing.Type != Creature.Type)
                {
                    continue;
                }
                const int32 Sector = Actor.FindWadSector(FVector2D(Thing.X, Thing.Y));
                if (!Map.Sectors.IsValidIndex(Sector))
                {
                    Output.Logf(TEXT("Creature thing %d (%s) falls outside the authored floor."), Id, Creature.Name);
                    return false;
                }
                // L151's original slice object is an existing save/checkpoint identity.
                // Keep its actor and primary tag instead of creating a generic Thing31 duplicate.
                const bool bSlice = bL151 && Id == 31 && Creature.Type == 3002;
                const FString Tag = bSlice ? TEXT("L151 Gaiseric Magician")
                    : FString::Printf(TEXT("WAD Creature Thing %d"), Id);
                auto* Enemy = ImportSliceThing<ANativeWadGuardian>(World, Map, Id,
                    Actor.GetWalkingHeight(Sector) + Profile.CollisionHalfHeight + 2.0, *Tag);
                if (!Enemy)
                {
                    return false;
                }
                FWadEncounterProfile PlacementProfile = Profile;
                if (bSlice) { PlacementProfile.Name = TEXT("Gaiseric Magician"); }
                Enemy->Configure(Plane, Standing, Downed, Attacking, Hurt, Dart, PlacementProfile);
                ++Count;
            }
            Output.Logf(TEXT("Imported %d authored %s placements (thing type %d)."), Count, Creature.Name, Creature.Type);
        }
        return !bAssetError;
    }

    static bool InstallL60Generators(UWorld& World, ANativeWadLevel& Actor, const FString& WadPath, const FWadEncounterProfile& Profile,
        TFunctionRef<void(ANativeWadGuardian&)> Configure, FOutputDevice& Output)
    {
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToStringArray(Lines, *FPaths::ChangeExtension(WadPath, TEXT("GEN"))))
        {
            return false;
        }
        Actor.CreatureGenerators.Reset();
        for (const FString& Line : Lines)
        {
            const int32 Comment = Line.Find(TEXT(";"));
            const FString Payload = Comment == INDEX_NONE ? Line : Line.Left(Comment);
            TArray<FString> Words;
            Payload.ParseIntoArrayWS(Words);
            if (Words.IsEmpty())
            {
                continue;
            }
            int32 Fields[10];
            if (Words.Num() != 11 || Words[0] != TEXT("G"))
            {
                return false;
            }
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fields); ++Index)
            {
                if (!FDefaultValueHelper::ParseInt(Words[Index + 1], Fields[Index]))
                {
                    return false;
                }
            }
            // L60 has finite, initially inactive crossbowman generators with fixed intervals.
            if (Fields[0] != NativeWadRules::ChurchFootKnight || Fields[3] < 0 || Fields[3] > MAX_uint16
                || Fields[4] <= 0 || Fields[5] != 0 || Fields[8] != 0 || Fields[9] <= 0 || Fields[9] > 40)
            {
                return false;
            }
            const FVector2D XY(Fields[1], Fields[2]);
            const int32 Sector = Actor.FindWadSector(XY);
            if (Sector == INDEX_NONE)
            {
                return false;
            }
            const int32 Id = Actor.CreatureGenerators.Num();
            FWadCreatureGenerator& Generator = Actor.CreatureGenerators.Add(Id);
            Generator.Sector = Sector;
            Generator.Interval = Fields[4];
            const FVector Position(XY, Actor.GetWalkingHeight(Sector) + Profile.CollisionHalfHeight + 2.0);
            const FRotator Rotation(0, Fields[3] * (360.0 / 65536.0), 0);
            for (int32 Index = 0; Index < Fields[9]; ++Index)
            {
                const FString Label = FString::Printf(TEXT("L60 Generator %d Knight %d"), Id, Index);
                ANativeWadGuardian* Knight = ImportTaggedActor<ANativeWadGuardian>(World, Position, Rotation, *Label);
                if (!Knight)
                {
                    return false;
                }
                Knight->SetActorLocationAndRotation(Position, Rotation);
                Configure(*Knight);
                Knight->SetSpawned(false);
                Generator.Creatures.Add(Knight);
            }
            Output.Logf(TEXT("Imported L60 knight generator %d with %d releases at %.0fs intervals."), Id, Fields[9], Generator.Interval);
        }
        return Actor.CreatureGenerators.Num() == 4;
    }

    bool InstallChurchEncounters(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath, FOutputDevice& Output)
    {
        using namespace NativeWadRules;
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (!Plane)
        {
            return false;
        }
        for (const bool bMounted : {false, true})
        {
            const int32 Type = bMounted ? ChurchMountedKnight : ChurchFootKnight;
            FWadCreatureArtSet Art;if(!ResolveWadKnightArt(bMounted,Art,Output)){return false;}
            auto* Standing=SpriteMaterialRequest(Art.Standing);
            auto* Attack=bMounted?Standing:SpriteMaterialRequest(Art.Attacking);
            auto* Hurt=SpriteMaterialRequest(Art.Hurt);
            auto* Down=SpriteMaterialRequest(Art.Downed);
            auto* Bolt=SpriteMaterialRequest(Art.Bolt);
            if (!Standing || !Attack || !Hurt || !Down || !Bolt)
            {
                return false;
            }
            // CREDATA.H supplies combat values, while the object definitions supply radius and standing sprite size.
            FWadEncounterProfile Profile;
            Profile.Name = bMounted ? TEXT("Mounted Knight of Andrew") : TEXT("Knight of Andrew Crossbowman");
            Profile.MaxHealth = 3000;
            Profile.RetreatHealth = bMounted ? 0 : 500;
            Profile.MeleeDamage = bMounted ? 200 : 0;
            Profile.BoltDamage = ChurchBoltDamage;
            Profile.BoltRange = 1000;
            Profile.MeleeDelayUpdates = 10;
            Profile.RangedDelayUpdates = 20;
            Profile.CollisionRadius = bMounted ? 32.0f : 20.0f;
            Profile.SpriteSize = bMounted ? FVector2D(101, 83) : FVector2D(61, 62);
            Profile.CollisionHalfHeight = float(Profile.SpriteSize.Y * 0.5);
            Profile.WalkSpeed = bMounted ? 154.0f : 105.0f;
            Profile.UpdateTicks = 7;
            Profile.RegenPerUpdate = bMounted ? 5 : 1;
            Profile.MeleeRange = bMounted ? 75.0f : 60.0f;
            Profile.VisionHalfAngle = bMounted ? 67.5f : 90.0f;
            Profile.bKeepsBoltDistance = true;
            const auto Configure = [&](ANativeWadGuardian& Knight)
            {
                Knight.Configure(Plane, Standing, Down, Attack, Hurt, Bolt, Profile);
            };
            int32 Count = 0;
            for (int32 Id = 0; Id < Map.Things.Num(); ++Id)
            {
                const FWadThing& Thing = Map.Things[Id];
                if (Thing.Type != Type)
                {
                    continue;
                }
                const int32 Sector = Actor.FindWadSector(FVector2D(Thing.X, Thing.Y));
                if (!Map.Sectors.IsValidIndex(Sector))
                {
                    Output.Logf(TEXT("%s thing %d falls outside the authored floor."), *Profile.Name, Id);
                    return false;
                }
                const FString Tag = FString::Printf(TEXT("WAD Knight Thing %d"), Id);
                auto* Knight = ImportSliceThing<ANativeWadGuardian>(World, Map, Id,
                    Actor.GetWalkingHeight(Sector) + Profile.CollisionHalfHeight + 2.0, *Tag);
                if (!Knight)
                {
                    return false;
                }
                Configure(*Knight);
                ++Count;
            }
            Output.Logf(TEXT("Imported %d authored %s placements (thing type %d)."), Count, *Profile.Name, Type);
            if (!bMounted && FPaths::GetBaseFilename(WadPath).Equals(TEXT("L60"), ESearchCase::IgnoreCase)
                && !InstallL60Generators(World, Actor, WadPath, Profile, Configure, Output))
            {
                Output.Log(TEXT("Could not import the authored L60 knight generators."));
                return false;
            }
        }
        return !bAssetError;
    }

    bool InstallL22Journal(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        return InstallQuestPickup(World, Actor, Map, NativeWadRules::JugurthaJournal, TEXT("JugurthasJournal"), TEXT("L22 Jugurtha Journal"), Output);
    }

    bool InstallL151Key(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        Actor.InitializeTopology();
        return InstallQuestPickup(World, Actor, Map, NativeWadRules::ElmoreKey5, TEXT("ElmoreKey5"), TEXT("L151 Key 5"), Output, FWadLevelCheckpoint::ElmoreKeysRevision);
    }

    bool InstallQuestPickup(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, int32 Type,
        const TCHAR* Asset, const TCHAR* Label, FOutputDevice& Output,
        int32 CheckpointRevision = 0, bool bFollowFloor = false)
    {
        const int32 Index = Map.Things.IndexOfByPredicate([Type](const FWadThing& Thing) { return Thing.Type == Type; });
        if (!Map.Things.IsValidIndex(Index))
        {
            Output.Logf(TEXT("The source pickup for %s was not found."), Label);
            return false;
        }
        const FWadThing& Thing = Map.Things[Index];
        const int32 Sector = Actor.FindWadSector(FVector2D(Thing.X, Thing.Y));
        if (!Map.Sectors.IsValidIndex(Sector))
        {
            return false;
        }
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        FWadArtRequest Request;if(!ReadWadFixedArtRequest(Asset,Request)){return false;}
        Request.SourceTypes.AddUnique(Type);auto* Image=SpriteMaterialRequest(Request);
        if (!Plane || !Image)
        {
            return false;
        }
        auto* Pickup = ImportSliceThing<ANativeWadPickup>(World, Map, Index, Map.Sectors[Sector].FloorHeight + 12.0, Label);
        if (!Pickup)
        {
            return false;
        }
        Pickup->Configure(Plane, Image, Type, CheckpointRevision);
        if (bFollowFloor && !Pickup->AttachToComponent(Actor.Sectors[Sector].Floor, FAttachmentTransformRules::KeepWorldTransform))
        {
            Output.Logf(TEXT("Could not attach %s to its moving floor."), Label);
            return false;
        }
        Output.Logf(TEXT("Imported %s from Thing %d in sector %d."), Label, Index, Sector);
        return true;
    }

    bool InstallPuzzleSwitch(ANativeWadLevel& Actor, int32 SwitchSide, FOutputDevice& Output)
    {
        if (!Actor.Sides.IsValidIndex(SwitchSide))
        {
            return false;
        }
        const UStaticMeshComponent* Switch = Actor.Sides[SwitchSide].Bands[uint8(EWadWallBand::Lower)];
        Parents[uint8(EWadWallBlend::Opaque)] = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/AAReview/M_AANativeOpaque.M_AANativeOpaque"));
        if (!Switch || !Switch->GetMaterial(0) || !Parents[uint8(EWadWallBlend::Opaque)] || !Texture(TEXT("SWIT1U")))
        {
            Output.Logf(TEXT("The switch at source sidedef %d could not be installed."), SwitchSide);
            return false;
        }
        Actor.ActivitySwitchDown = Switch->GetMaterial(0);
        Actor.ActivitySwitchUp = Material(TEXT("SWIT1U"), EWadWallBlend::Opaque);
        return Actor.ActivitySwitchUp != nullptr && !bAssetError;
    }

    static bool UpdateSavedDoors(UWorld& World, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        ANativeWadLevel* Actor = FindMatchingLevel(World, Map);
        if (!Actor)
        {
            Output.Log(TEXT("The open level needs exactly one native WAD actor matching the source map."));
            return false;
        }
        TArray<FAAWadNativeDoor> Doors;
        if (!BuildDoors(Map, Doors, Output))
        {
            return false;
        }
        for (const FAAWadNativeDoor& Door : Doors)
        {
            FVector2D Heights;
            if (!Actor->GetSectorSurfaceHeights(Door.Sector, Heights)
                || !Heights.Equals(FVector2D(Door.ClosedZ, Door.ClosedZ)))
            {
                Output.Logf(TEXT("Door sector %d needs its authored closed height before installing door controls."), Door.Sector);
                return false;
            }
        }
        Actor->Modify();
        Swap(Actor->Doors, Doors);
        if (!SaveAsset(World, *FPackageName::GetMapPackageExtension()))
        {
            Swap(Actor->Doors, Doors);
            return false;
        }
        Output.Logf(TEXT("Saved %d authored WAD doors in %s."), Actor->Doors.Num(), *World.GetOutermost()->GetName());
        return true;
    }

    template <typename T>
    T* FindOrCreateAsset(const FString& Folder, const FString& Name)
    {
        const FString Path = AssetRoot / Folder / Name;
        if (FPackageName::DoesPackageExist(Path))
        {
            return LoadObject<T>(nullptr, *(Path + TEXT(".") + Name));
        }
        UPackage* Package = CreatePackage(*Path);
        T* Asset = FindObject<T>(Package, *Name);
        if (!Asset)
        {
            Asset = NewObject<T>(Package, *Name, AssetFlags);
            FAssetRegistryModule::AssetCreated(Asset);
        }
        return Asset;
    }

    void QueueSave(UObject& Asset)
    {
        Asset.MarkPackageDirty();
        AssetsToSave.AddUnique(&Asset);
    }

    UMaterial* SpriteMaterialFixed(const FString& Key,FIntPoint* Size=nullptr)
    {FWadArtRequest Request;if(!ReadWadFixedArtRequest(Key,Request)){return nullptr;}return SpriteMaterialRequest(Request,Size);}

    UMaterial* SpriteMaterialRequest(const FWadArtRequest& Request,FIntPoint* Size=nullptr)
    {
        auto* Material=SpriteMaterial(Request.AssetName,Request.Picture,Size,Request.ColorTable);if(!Material){return nullptr;}
        for(const auto& Expr:Material->GetExpressionCollection().Expressions)
        {
            auto* Sample=Cast<UMaterialExpressionTextureSample>(Expr);auto* Texture=Sample?Cast<UTexture2D>(Sample->Texture):nullptr;
            const auto* Saved=Texture?NativeWadArt::GetSource(*Texture):nullptr;
            if(Saved)
            {
                if(!bArtManifestLoaded)
                {
                    TArray<FWadArtRequest> Requests;if(!ReadWadCreatureArtRequests(Requests,*GWarn)){return nullptr;}
                    for(const auto& Entry:Requests){ArtManifest.Add(Entry.AssetName.ToUpper(),Entry);}bArtManifestLoaded=true;
                }
                const auto* Canonical=ArtManifest.Find(Request.AssetName.ToUpper());
                const auto& Identity=Canonical&&Canonical->Picture.Equals(Request.Picture,ESearchCase::IgnoreCase)
                    &&Canonical->ColorTable==Request.ColorTable&&Canonical->bMirrored==Request.bMirrored?*Canonical:Request;
                auto Source=*Saved;Source.SourceTypes=Identity.SourceTypes;
                for(int32 Type:Request.SourceTypes){Source.SourceTypes.AddUnique(Type);}Source.SourceTypes.Sort();Source.bMirrored=Identity.bMirrored;
                if(!NativeWadArt::RecordSource(*Texture,Source)){return nullptr;}QueueSave(*Texture);
            }
        }
        return Material;
    }

    bool RecordInterfaceItemIdentity(UTexture2D& Texture,const FString& Name,const FString& PicturePath,TConstArrayView<uint8> ColorTable,int32 FullType)
    {
        if(FullType==INDEX_NONE){return true;}const auto* Saved=NativeWadArt::GetSource(Texture);TArray64<uint8> Actual;
        if(!Saved||Saved->Palette!=EWadArtPalette::InterfaceGame||Saved->ResourcePath!=TEXT("OBJS/")+PicturePath
            ||Saved->ColorTable.Num()!=ColorTable.Num()||(ColorTable.Num()&&FMemory::Memcmp(Saved->ColorTable.GetData(),ColorTable.GetData(),ColorTable.Num()))
            ||Saved->MipSHA1.Num()!=1||!Texture.Source.GetMipData(Actual,0)
            ||Saved->MipSHA1[0]!=NativeWadArt::SHA1(MakeArrayView(Actual.GetData(),int32(Actual.Num())))){return true;} // Preserve unproven overrides.
        if(!bArtManifestLoaded)
        {TArray<FWadArtRequest> Requests;if(!ReadWadCreatureArtRequests(Requests,*GWarn)){return false;}for(const auto& R:Requests){ArtManifest.Add(R.AssetName.ToUpper(),R);}bArtManifestLoaded=true;}
        auto Source=*Saved;const auto* Canonical=ArtManifest.Find(Name.ToUpper());
        if(Canonical&&Canonical->Picture==PicturePath&&Canonical->ColorTable==Source.ColorTable){Source.SourceTypes=Canonical->SourceTypes;}
        else{Source.SourceTypes.AddUnique(FullType);Source.SourceTypes.Sort();}
        if(Source.SourceTypes!=Saved->SourceTypes){if(!NativeWadArt::RecordSource(Texture,Source)){return false;}QueueSave(Texture);}
        return true;
    }

    UTexture2D* InterfaceIcon(const FString& Name,const FString& PicturePath,TConstArrayView<uint8> ColorTable={},int32 FullType=INDEX_NONE)
    {
        const FString Package=AssetRoot/TEXT("Things/T_")+Name;
        if(FPackageName::DoesPackageExist(Package))
        {auto* Texture=LoadObject<UTexture2D>(nullptr,*(Package+TEXT(".T_")+Name));return Texture&&RecordInterfaceItemIdentity(*Texture,Name,PicturePath,ColorTable,FullType)?Texture:nullptr;}
        FIntPoint Size;TArray<FColor> Pixels;if(!LoadWadSprite(PicturePath,Size,Pixels,ColorTable,EWadArtPalette::InterfaceGame)){return nullptr;}
        auto* Texture=FindOrCreateAsset<UTexture2D>(TEXT("Things"),TEXT("T_")+Name);if(!Texture){return nullptr;}
        Texture->Source.Init(Size.X,Size.Y,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Pixels.GetData()));
        Texture->CompressionSettings=TC_EditorIcon;Texture->MipGenSettings=TMGS_NoMipmaps;Texture->Filter=TF_Nearest;
        Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->NeverStream=true;Texture->SRGB=true;
        if(!NativeWadArt::RecordPicture(*Texture,EWadArtEncoding::Sprite,EWadArtPalette::InterfaceGame,TEXT("OBJS/")+PicturePath,Size,Pixels,true,ColorTable)){return nullptr;}
        if(!RecordInterfaceItemIdentity(*Texture,Name,PicturePath,ColorTable,FullType)){return nullptr;}
        Texture->PostEditChange();QueueSave(*Texture);return Texture;
    }

    UMaterial* SpriteMaterial(const FString& Name, const FString& PicturePath, FIntPoint* OutSize = nullptr,
        TConstArrayView<uint8> ColorTable = {})
    {
        FIntPoint Size;
        TArray<FColor> Pixels;
        if (!LoadWadSprite(PicturePath, Size, Pixels, ColorTable,EWadArtPalette::WorldStandard))
        {
            return nullptr;
        }
        if (OutSize)
        {
            *OutSize = Size;
        }
        UTexture2D* Picture=nullptr;
        if(AssetRoot==TEXT("/Game/WadInterface/Inventory"))
        {TGuardValue<FString> WorldRoot(AssetRoot,TEXT("/Game/WadWorldArt/Items"));Picture=FindOrCreateAsset<UTexture2D>(TEXT(""),TEXT("T_")+Name);}
        else{Picture=FindOrCreateAsset<UTexture2D>(TEXT("Things"),TEXT("T_")+Name);}
        UMaterial* Result = FindOrCreateAsset<UMaterial>(TEXT("Things"), TEXT("M_") + Name);
        if (!Picture || !Result)
        {
            return nullptr;
        }
        Picture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
        if(!NativeWadArt::RecordPicture(*Picture,EWadArtEncoding::Sprite,EWadArtPalette::WorldStandard,
            TEXT("OBJS/")+PicturePath,Size,Pixels,true,ColorTable)){return nullptr;}
        Picture->CompressionSettings = TC_EditorIcon;
        Picture->MipGenSettings = TMGS_NoMipmaps;
        Picture->AddressX = TA_Clamp;
        Picture->AddressY = TA_Clamp;
        Picture->Filter = TF_Nearest;
        Picture->NeverStream = true;
        Picture->SRGB = true;
        Picture->PostEditChange();
        QueueSave(*Picture);

        Result->SetShadingModel(MSM_Unlit);
        Result->BlendMode = BLEND_Masked;
        Result->TwoSided = true;
        auto& Expressions = Result->GetExpressionCollection();
        Expressions.Empty();
        auto* Sample = NewObject<UMaterialExpressionTextureSample>(Result);
        Sample->Texture = Picture;
        auto* Emissive = NewObject<UMaterialExpressionMultiply>(Result);
        Emissive->A.Connect(0, Sample);
        Emissive->ConstB = 0.35f;
        Expressions.AddExpression(Sample);
        Expressions.AddExpression(Emissive);
        Result->GetEditorOnlyData()->EmissiveColor.Connect(0, Emissive);
        Result->GetEditorOnlyData()->OpacityMask.Connect(4, Sample);
        Result->PostEditChange();
        QueueSave(*Result);
        return Result;
    }

    template<class T>
    static T* ImportSliceThing(UWorld& World, const FDoomWadMapData& Map, int32 ThingId, double CenterZ, const TCHAR* Name)
    {
        const FWadThing& Thing = Map.Things[ThingId];
        return ImportTaggedActor<T>(World, FVector(Thing.X, Thing.Y, CenterZ), FRotator(0, Thing.Angle * 45.0, 0), Name);
    }

    template<class T>
    static T* ImportTaggedActor(UWorld& World, const FVector& Position, const FRotator& Rotation, const TCHAR* Name)
    {
        const FName Tag(Name);
        for (TActorIterator<T> Actor(&World); Actor; ++Actor)
        {
            if (Actor->ActorHasTag(Tag))
            {
                Actor->Modify();
                return *Actor;
            }
        }
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        T* Actor = World.SpawnActor<T>(Position, Rotation, Params);
        if (Actor)
        {
            Actor->Tags.Add(Tag);
            Actor->SetActorLabel(Name);
        }
        return Actor;
    }

    static bool InstallActivities(ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        const TCHAR* ScriptName, TConstArrayView<int32> EntryActivities, FOutputDevice& Output, TConstArrayView<int32> UnavailableSounds = {})
    {
        FString ScriptPath = FPaths::GetPath(WadPath) / ScriptName;
        if (!FPaths::FileExists(ScriptPath))
        {
            ScriptPath = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe") / ScriptName;
        }
        TArray<FWadScriptActivity> Activities;
        if (!ImportWadScriptActivities(ScriptPath, EntryActivities, Map.Sectors.Num(), Map.Sides.Num(), Activities, Output))
        {
            Output.Logf(TEXT("Failed to import WAD activities from %s."), *ScriptPath);
            return false;
        }
        if (!ImportWadSounds(FPaths::GetPath(ScriptPath) / TEXT("SOUNDS.RES"), Activities, Actor.ActivitySounds, Output, UnavailableSounds))
        {
            Output.Log(TEXT("Failed to import the sound samples used by the WAD script."));
            return false;
        }
        Actor.ImportedActivities = MoveTemp(Activities);
        Actor.ActivitySectors.Reset();
        for (int32 Index = 0; Index < Map.Sectors.Num(); ++Index)
        {
            const int32 Activity = Map.Sectors[Index].Type;
            Actor.Sectors[Index].Activity = Activity;
            if (Activity && EntryActivities.Contains(Activity))
            {
                Actor.ActivitySectors.Add(Index);
            }
        }
        for (int32 Index = 0; Index < Map.Lines.Num(); ++Index)
        {
            const int32 Activity = Map.Lines[Index].Special;
            Actor.Lines[Index].Activity = EntryActivities.Contains(Activity) ? Activity : 0;
        }
        Output.Logf(TEXT("Installed %d activities from %s."), Actor.ImportedActivities.Num(), ScriptName);
        return true;
    }

    bool InstallL30Slice(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        FOutputDevice& Output)
    {
        if (!Map.Lines.IsValidIndex(1182) || Map.Lines[1182].Special != 40
            || !Map.Sectors.IsValidIndex(177) || Map.Sectors[129].CeilingHeight != 0
            || Map.Sectors[163].Type != 15 || Map.Sectors[167].Type != 19
            || !Map.Sides.IsValidIndex(1636) || !Map.Things.IsValidIndex(300) || Map.Things[9].Type != 1018
            || Map.Things[210].Type != NativeWadRules::Berry || Map.Things[300].Type != NativeWadRules::IronDagger)
        {
            Output.Log(TEXT("The source does not match the L30 script and encounter records."));
            return false;
        }
        constexpr int32 EntryActivities[] = {0, 15, 16, 17, 18, 19, 21, 22, 31, 40, 201};
        if (!InstallActivities(Actor, Map, WadPath, TEXT("S30.SRP"), EntryActivities, Output))
        {
            return false;
        }
        Parents[uint8(EWadWallBlend::Opaque)] = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/AAReview/M_AANativeOpaque.M_AANativeOpaque"));
        const UStaticMeshComponent* OriginalSwitch = Actor.Sides[1636].Bands[uint8(EWadWallBand::Lower)];
        if (!Parents[uint8(EWadWallBlend::Opaque)] || !Texture(TEXT("SWIT1U")) || !OriginalSwitch || !OriginalSwitch->GetMaterial(0))
        {
            return false;
        }
        Actor.ActivitySwitchUp = Material(TEXT("SWIT1U"), EWadWallBlend::Opaque);
        Actor.ActivitySwitchDown = OriginalSwitch->GetMaterial(0);

        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        UMaterial* GuardianArt = SpriteMaterialFixed(TEXT("ElfGuardian"));
        UMaterial* DownedArt = SpriteMaterialFixed(TEXT("ElfGuardianDowned"));
        UMaterial* AttackArt = SpriteMaterialFixed(TEXT("ElfGuardianAttack"));
        UMaterial* HurtArt = SpriteMaterialFixed(TEXT("ElfGuardianHurt"));
        UMaterial* BoltArt = SpriteMaterialFixed(TEXT("GuardianBolt"));
        UMaterial* BerryArt = SpriteMaterialFixed(TEXT("Berry"));
        UMaterial* DaggerArt = SpriteMaterialFixed(TEXT("IronDagger"));
        Actor.ScriptMissileArt = SpriteMaterialFixed(TEXT("PoisonMissile"));
        Actor.ScriptMissileMesh = Plane;
        if (!Plane || !GuardianArt || !DownedArt || !AttackArt || !HurtArt || !BoltArt || !BerryArt || !DaggerArt
            || !Actor.ScriptMissileArt)
        {
            Output.Log(TEXT("Failed to save an original L30 encounter sprite."));
            return false;
        }
        const double Floor = Map.Sectors[108].FloorHeight;
        ANativeWadGuardian* Guardian = ImportSliceThing<ANativeWadGuardian>(World, Map, 9, Floor + 28.0, TEXT("L30 Elf Guardian"));
        ANativeWadPickup* Berry = ImportSliceThing<ANativeWadPickup>(World, Map, 210, Floor + 10.0, TEXT("L30 Berry Pickup"));
        ANativeWadPickup* Dagger = ImportSliceThing<ANativeWadPickup>(World, Map, 300, Floor + 10.0, TEXT("L30 Iron Dagger"));
        if (!Guardian || !Berry || !Dagger)
        {
            return false;
        }
        Guardian->Configure(Plane, GuardianArt, DownedArt, AttackArt, HurtArt, BoltArt, FWadEncounterProfile());
        Berry->Configure(Plane, BerryArt, Map.Things[210].Type);
        Dagger->Configure(Plane, DaggerArt, Map.Things[300].Type);
        Output.Log(TEXT("Installed the L30 activities and original Guardian, berry, and iron dagger placements."));
        return !bAssetError;
    }

    bool InstallL301Encounter(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        FOutputDevice& Output)
    {
        constexpr int32 GuardianThing = 246;
        constexpr int32 GuardianSector = 44;
        constexpr int32 EntryActivities[] = {0};
        if (!Map.Things.IsValidIndex(GuardianThing) || Map.Things[GuardianThing].Type != 1018
            || !Map.Sectors.IsValidIndex(GuardianSector)
            || !InstallActivities(Actor, Map, WadPath, TEXT("S301.SRP"), EntryActivities, Output))
        {
            return false;
        }
        const auto LoadGuardianMaterial = [](const TCHAR* Name)
        {
            const FString AssetPath = FString::Printf(TEXT("/Game/Maps/L30_Assets/Things/%s.%s"), Name, Name);
            return LoadObject<UMaterialInterface>(nullptr, *AssetPath);
        };
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Stand = LoadGuardianMaterial(TEXT("M_ElfGuardian"));
        auto* Down = LoadGuardianMaterial(TEXT("M_ElfGuardianDowned"));
        auto* Attack = LoadGuardianMaterial(TEXT("M_ElfGuardianAttack"));
        auto* Hurt = LoadGuardianMaterial(TEXT("M_ElfGuardianHurt"));
        auto* Bolt = LoadGuardianMaterial(TEXT("M_GuardianBolt"));
        if (!Plane || !Stand || !Down || !Attack || !Hurt || !Bolt)
        {
            return false;
        }
        ANativeWadGuardian* Guardian = ImportSliceThing<ANativeWadGuardian>(World, Map, GuardianThing,
            Map.Sectors[GuardianSector].FloorHeight + 28.0, TEXT("L301 Elf Guardian 246"));
        if (!Guardian)
        {
            return false;
        }
        Guardian->Configure(Plane, Stand, Down, Attack, Hurt, Bolt, FWadEncounterProfile());
        Output.Log(TEXT("Installed L301's initial activity and authored Guardian thing 246 in sector 44."));
        return true;
    }

    bool InstallL151Slice(UWorld& World, ANativeWadLevel& Actor, const FDoomWadMapData& Map, const FString& WadPath,
        FOutputDevice& Output)
    {
        constexpr int32 MageThing = 31;
        constexpr int32 PotionThing = 224;
        constexpr int32 EntryActivities[] = {0, 1};
        constexpr int32 LiftSound = 1514;
        const int32 UnavailableSounds[] = {LiftSound};
        const FWadSoundSample ExistingLiftSound = Actor.ActivitySounds.FindRef(LiftSound);
        if (!Map.Sectors.IsValidIndex(31) || Map.Sectors[31].Type != 1 || !Map.Things.IsValidIndex(PotionThing)
            || Map.Things[MageThing].Type != 3002 || Map.Things[PotionThing].Type != NativeWadRules::FeatherfallPotion
            || !InstallActivities(Actor, Map, WadPath, TEXT("S151.SRP"), EntryActivities, Output, UnavailableSounds))
        {
            Output.Log(TEXT("Unable to install the L151 lift and encounter."));
            return false;
        }
        if (!Actor.ActivitySounds.Contains(LiftSound) && !ExistingLiftSound.UnsignedSamples.IsEmpty())
        {
            Actor.ActivitySounds.Add(LiftSound, ExistingLiftSound);
        }
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        UMaterial* Stand = SpriteMaterialFixed(TEXT("GaisericMagician"));
        UMaterial* Down = SpriteMaterialFixed(TEXT("GaisericMagicianDowned"));
        UMaterial* Attack = SpriteMaterialFixed(TEXT("GaisericMagicianAttack"));
        UMaterial* Hurt = SpriteMaterialFixed(TEXT("GaisericMagicianHurt"));
        UMaterial* Missile = SpriteMaterialFixed(TEXT("MagicDart"));
        UMaterial* Potion = SpriteMaterialFixed(TEXT("FeatherfallPotion"));
        if (!Plane || !Stand || !Down || !Attack || !Hurt || !Missile || !Potion)
        {
            Output.Log(TEXT("Unable to load the original L151 encounter art."));
            return false;
        }
        ANativeWadGuardian* Mage = ImportSliceThing<ANativeWadGuardian>(World, Map, MageThing,
            Map.Sectors[19].FloorHeight + 28.0, TEXT("L151 Gaiseric Magician"));
        ANativeWadPickup* Item = ImportSliceThing<ANativeWadPickup>(World, Map, PotionThing,
            Map.Sectors[4].FloorHeight + 10.0, TEXT("L151 Potion of Featherfalling"));
        if (!Mage || !Item)
        {
            return false;
        }
        FWadEncounterProfile Profile;
        Profile.Name = TEXT("Gaiseric Magician");
        Profile.MaxHealth = 2500;
        Profile.RetreatHealth = 1000;
        Profile.MeleeDamage = 250;
        Profile.BoltDamage = 100;
        Profile.BoltRange = 10000;
        Profile.MeleeDelayUpdates = 10;
        Profile.RangedDelayUpdates = 25;
        Mage->Configure(Plane, Stand, Down, Attack, Hurt, Missile, Profile);
        Item->Configure(Plane, Potion, NativeWadRules::FeatherfallPotion);
        Output.Log(TEXT("Installed the L151 lift, Gaiseric Magician thing 31, and potion thing 224."));
        return !bAssetError && InstallRetreatEncounters(World, Actor, Map, Output, 0, true);
    }

    bool InstallDaySky(ANativeWadLevel& Actor, const FString& WadPath, FOutputDevice& Output)
    {
        if (!Actor.Sectors.ContainsByPredicate([](const FAAWadNativeSector& Sector) { return Sector.bOutside; }))
        {
            return true;
        }
        FString Info;
        TArray<FString> Tokens;
        if (!FFileHelper::LoadFileToString(Info, *FPaths::ChangeExtension(WadPath, TEXT("I"))))
        {
            return true;
        }
        Info.ParseIntoArrayWS(Tokens);
        if (Tokens.Num() < 2)
        {
            return true;
        }
        const FString& PictureName = Tokens[1];
        FIntPoint Size;
        TArray<FColor> Pixels;
        if (!LoadWadBackdrop(PictureName, Size, Pixels,EWadArtPalette::WorldStandard))
        {
            Output.Logf(TEXT("Unable to decode authored WAD backdrop %s."), *PictureName);
            return false;
        }
        const FString Name = FPaths::GetBaseFilename(PictureName).ToUpper();
        UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        UTexture2D* Picture = FindOrCreateAsset<UTexture2D>(TEXT("Sky"), TEXT("T_") + Name);
        UMaterial* Material = FindOrCreateAsset<UMaterial>(TEXT("Sky"), TEXT("M_") + Name);
        if (!Sphere || !Picture || !Material)
        {
            return false;
        }
        Picture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
        if(!NativeWadArt::RecordPicture(*Picture,EWadArtEncoding::Backdrop,EWadArtPalette::WorldStandard,
            TEXT("BACKDROP/")+PictureName,Size,Pixels,false)){return false;}
        Picture->CompressionSettings = TC_EditorIcon;
        Picture->MipGenSettings = TMGS_NoMipmaps;
        Picture->Filter=TF_Nearest;
        Picture->AddressX = TA_Clamp;
        Picture->AddressY = TA_Clamp;
        Picture->NeverStream = true;
        Picture->SRGB = true;
        Picture->PostEditChange();
        QueueSave(*Picture);

        Material->SetShadingModel(MSM_Unlit);
        Material->TwoSided = true;
        Material->bIsSky = true;
        auto& Expressions = Material->GetExpressionCollection();
        Expressions.Empty();
        auto* Direction = NewObject<UMaterialExpressionCameraVectorWS>(Material);
        auto* UV = NewObject<UMaterialExpressionCustom>(Material);
        UV->Description = TEXT("WAD sky backdrop projection");
        UV->OutputType = CMOT_Float2;
        UV->Inputs.SetNum(1);
        UV->Inputs[0].InputName = TEXT("ViewToCamera");
        UV->Inputs[0].Input.Connect(0, Direction);
        // MapSetBackdrop mirrors the picture horizontally and repeats the pair twice per turn.
        UV->Code = TEXT("float3 View = -normalize(ViewToCamera);\n"
            "float Turns = atan2(View.y, View.x) / 6.28318530718;\n"
            "float U = 1.0 - abs(frac(-2.0 * Turns) * 2.0 - 1.0);\n"
            "float V = saturate(0.6 - asin(clamp(View.z, -1.0, 1.0)) / 1.57079632679);\n"
            "return float2(U, V);");
        auto* Sample = NewObject<UMaterialExpressionTextureSample>(Material);
        Sample->Texture = Picture;
        Sample->Coordinates.Connect(0, UV);
        auto* Brightness = NewObject<UMaterialExpressionScalarParameter>(Material);
        Brightness->ParameterName = TEXT("SkyBrightness");
        Brightness->DefaultValue = 1.0f;
        auto* Emissive = NewObject<UMaterialExpressionMultiply>(Material);
        Emissive->A.Connect(0, Sample);
        Emissive->B.Connect(0, Brightness);
        Expressions.AddExpression(Direction);
        Expressions.AddExpression(UV);
        Expressions.AddExpression(Sample);
        Expressions.AddExpression(Brightness);
        Expressions.AddExpression(Emissive);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Emissive);
        Material->PostEditChange();
        QueueSave(*Material);

        if (!Actor.DaySky)
        {
            Actor.DaySky = AddMesh(Actor, Sphere, TEXT("AuthoredBackdrop"), false, false, Material);
            Actor.DaySky->SetRelativeScale3D(FVector(1600.0));
            Actor.DaySky->SetCastShadow(false);
            Actor.DaySky->SetVisibleInRayTracing(false);
            Actor.DaySky->RegisterComponent();
        }
        else
        {
            Actor.DaySky->SetMaterial(0, Material);
        }
        NativeWadNightVision::MarkSky(*Actor.DaySky);
        Output.Logf(TEXT("Imported WAD backdrop %s (%d x %d)."), *PictureName, Size.X, Size.Y);
        return true;
    }

    UTexture2D* Texture(const FString& Name)
    {
        if (!HasTexture(Name))
        {
            return nullptr;
        }
        if (UTexture2D** Cached = Textures.Find(Name))
        {
            return *Cached;
        }
        UTexture2D* Source = LoadWadSurfaceTexture(Name);
        if (!Source)
        {
            UE_LOG(LogTemp, Warning, TEXT("Native WAD import uses the default material for missing texture %s."), *Name);
            Textures.Add(Name, nullptr);
            return nullptr;
        }
        UTexture2D* Asset = FindOrCreateAsset<UTexture2D>(TEXT("Textures"), TEXT("T_") + Name);
        if (!Asset)
        {
            bAssetError = true;
            return nullptr;
        }
        const auto* Provenance=NativeWadArt::GetSource(*Source);
        if(!Provenance||!Provenance->bAuthoredMips){bAssetError=true;return nullptr;}
        TArray<uint8> Bytes;
        for(auto& Mip:Source->GetPlatformData()->Mips)
        {
            const auto* Data=static_cast<const uint8*>(Mip.BulkData.LockReadOnly());
            Bytes.Append(Data,int32(Mip.BulkData.GetBulkDataSize()));Mip.BulkData.Unlock();
        }
        Asset->Source.Init(Provenance->OriginalSize.X,Provenance->OriginalSize.Y,1,Provenance->MipSHA1.Num(),TSF_BGRA8,Bytes.GetData());
        if(!NativeWadArt::RecordSource(*Asset,*Provenance)){bAssetError=true;return nullptr;}
        Asset->CompressionSettings = TC_EditorIcon;
        Asset->MipGenSettings = TMGS_LeaveExistingMips;
        Asset->NeverStream = true;
        Asset->Filter = TF_Nearest;
        Asset->SRGB = true;
        Asset->PostEditChange();
        QueueSave(*Asset);
        Textures.Add(Name, Asset);
        return Asset;
    }

    UMaterialInterface* Material(const FString& TextureName, EWadWallBlend Blend)
    {
        const uint8 Index = uint8(Blend);
        UTexture2D* Image = Texture(TextureName);
        if (!Image)
        {
            return Parents[Index];
        }
        const FString Name = FString::Printf(TEXT("MI_%d_%s"), Index, *TextureName);
        if (UMaterialInterface** Cached = Materials.Find(Name))
        {
            return *Cached;
        }
        UMaterialInstanceConstant* Asset = FindOrCreateAsset<UMaterialInstanceConstant>(TEXT("Materials"), Name);
        if (!Asset)
        {
            bAssetError = true;
            return Parents[Index];
        }
        if(!ConfigureWadSurfaceMipMaterial(*Parents[Index]->GetMaterial())){bAssetError=true;return Parents[Index];}
        if(Parents[Index]->GetOutermost()->IsDirty()){AssetsToSave.AddUnique(Parents[Index]);}
        Asset->SetParentEditorOnly(Parents[Index]);
        Asset->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SurfaceTexture")), Image);
        if(const auto* Provenance=NativeWadArt::GetSource(*Image))
        {Asset->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("WadSourceMipInfo")),FLinearColor(float(Provenance->OriginalSize.X),float(Provenance->OriginalSize.Y),float(Provenance->MipSHA1.Num()-1),0));}
        Asset->PostEditChange();
        QueueSave(*Asset);
        Materials.Add(Name, Asset);
        return Asset;
    }

    UStaticMesh* BuildMesh(const FString& Name, FWadMeshDescription& Geometry, UMaterialInterface* Material,
        bool bDistanceField, TArray<FKConvexElem> Hulls = {}, int32 FrontAxis = INDEX_NONE)
    {
        UStaticMesh* Mesh = FindOrCreateAsset<UStaticMesh>(TEXT("Meshes"), Name);
        if (!Mesh || Geometry.Description.Triangles().Num() == 0)
        {
            return nullptr;
        }
        Mesh->GetStaticMaterials().Reset();
        Mesh->GetStaticMaterials().Emplace(Material, SurfaceSlot, SurfaceSlot);
        if (FrontAxis != INDEX_NONE)
        {
            Mesh->GetSectionInfoMap().Set(0, 0, FMeshSectionInfo(0));
            Mesh->GetOriginalSectionInfoMap().Set(0, 0, FMeshSectionInfo(0));
            UMaterial* Shell = LoadOrCreateLightingShell();
            if (!Shell || !SplitLightingShell(*Mesh, Geometry.Description, FrontAxis, *Shell))
            {
                return nullptr;
            }
            if (Shell->GetOutermost()->IsDirty())
            {
                AssetsToSave.AddUnique(Shell);
            }
        }
        Mesh->SetNumSourceModels(1);
        FMeshBuildSettings& Settings = Mesh->GetSourceModel(0).BuildSettings;
        Settings.bRecomputeNormals = false;
        Settings.bRecomputeTangents = false;
        Settings.bGenerateLightmapUVs = false;
        Settings.bUseFullPrecisionUVs = true;
        Settings.DistanceFieldResolutionScale = bDistanceField ? 1.5f : 0.0f;
        Mesh->CreateMeshDescription(0, MoveTemp(Geometry.Description));
        Mesh->CommitMeshDescription(0);
        Mesh->CreateBodySetup();
        UBodySetup* Body = Mesh->GetBodySetup();
        Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
        Body->AggGeom.ConvexElems = MoveTemp(Hulls);
        Body->InvalidatePhysicsData();
        Mesh->Build(false);
        QueueSave(*Mesh);
        return Mesh;
    }

    bool LoadWallMeshes()
    {
        const TCHAR* Names[] = {TEXT("Opaque"), TEXT("Masked"), TEXT("Translucent")};
        for (uint8 Blend = 0; Blend < UE_ARRAY_COUNT(Names); ++Blend)
        {
            const FString Name = FString(TEXT("M_AANative")) + Names[Blend];
            const FString MaterialPath = FString(TEXT("/Game/AAReview/")) + Name + TEXT(".") + Name;
            Parents[Blend] = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
            if (!Parents[Blend])
            {
                return false;
            }
            FWadMeshDescription Geometry;
            const FVertexID A = Geometry.AddVertex(FVector3f(0,0,0));
            const FVertexID B = Geometry.AddVertex(FVector3f(0,0,WallMeshSize));
            const FVertexID C = Geometry.AddVertex(FVector3f(WallMeshSize,0,WallMeshSize));
            const FVertexID D = Geometry.AddVertex(FVector3f(WallMeshSize,0,0));
            Geometry.AddQuad(A, B, C, D);
            const bool bOpaque = Blend == uint8(EWadWallBlend::Opaque);
            if (bOpaque)
            {
                // Keep the textured face on the original linedef and give the solid side thickness for Lumen.
                const FVertexID BackA = Geometry.AddVertex(FVector3f(0,SlabThickness,0));
                const FVertexID BackB = Geometry.AddVertex(FVector3f(0,SlabThickness,WallMeshSize));
                const FVertexID BackC = Geometry.AddVertex(FVector3f(WallMeshSize,SlabThickness,WallMeshSize));
                const FVertexID BackD = Geometry.AddVertex(FVector3f(WallMeshSize,SlabThickness,0));
                Geometry.AddQuad(BackD, BackC, BackB, BackA);
                Geometry.AddQuad(B, A, BackA, BackB);
                Geometry.AddQuad(C, B, BackB, BackC);
                Geometry.AddQuad(D, C, BackC, BackD);
                Geometry.AddQuad(A, D, BackD, BackA);
            }
            WallMeshes[Blend] = BuildMesh(FString(TEXT("SM_Wall_")) + Names[Blend], Geometry,
                Parents[Blend], bOpaque, {}, bOpaque ? 1 : INDEX_NONE);
            if (!WallMeshes[Blend])
            {
                return false;
            }
        }
        return true;
    }

    UStaticMeshComponent* AddMesh(ANativeWadLevel& Actor, UStaticMesh* Mesh, const FString& Name, bool bCollision,
        bool bAffectsLumen, UMaterialInterface* Override = nullptr)
    {
        UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Actor, *Name, RF_Transactional);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetupAttachment(Actor.GetRootComponent());
        Component->SetCanEverAffectNavigation(false);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
        Component->SetAffectDistanceFieldLighting(bAffectsLumen);
        Component->SetEmissiveLightSource(bAffectsLumen);
        Component->SetStaticMesh(Mesh);
        if (Override)
        {
            Component->SetMaterial(0, Override);
        }
        Actor.AddInstanceComponent(Component);
        return Component;
    }

    UStaticMeshComponent* AddPlane(ANativeWadLevel& Actor, int32 SectorIndex, const FDoomWadSectorFootprint& Footprint,
        const FWadSector& Sector, bool bCeiling, const FString& TextureName, const FVector2D& Origin)
    {
        UMaterialInterface* SurfaceMaterial = Material(TextureName, EWadWallBlend::Opaque);
        const UTexture2D* Image = Textures.FindRef(TextureName);
        const FVector2D Size = Image ? FVector2D(Image->Source.GetSizeX(), Image->Source.GetSizeY()) : FVector2D(64.0, 64.0);
        const bool bSky = TextureName.StartsWith(TEXT("F_SKY"));
        const float Thickness = bCeiling ? SlabThickness : -SlabThickness;
        FWadMeshDescription Geometry;
        TArray<FVertexID> Front;
        TArray<FVertexID> Back;
        TArray<FVector2f> UVs;
        TArray<FKConvexElem> Hulls;
        Front.Reserve(Footprint.Vertices.Num());
        Back.Reserve(Footprint.Vertices.Num());
        UVs.Reserve(Footprint.Vertices.Num());
        Hulls.Reserve(Footprint.Triangles.Num() / 3);
        for (const FVector2D& Point : Footprint.Vertices)
        {
            const FVector2D Local = Point - Origin;
            Front.Add(Geometry.AddVertex(FVector3f(Local.X, Local.Y, 0.0f)));
            Back.Add(Geometry.AddVertex(FVector3f(Local.X, Local.Y, Thickness)));
            UVs.Emplace(Point.X / Size.X, Point.Y / Size.Y);
        }
        TMap<FIntPoint, FIntPoint> Boundary;
        for (int32 Index = 0; Index < Footprint.Triangles.Num(); Index += 3)
        {
            const int32 A = Footprint.Triangles[Index];
            const int32 B = Footprint.Triangles[Index + (bCeiling ? 1 : 2)];
            const int32 C = Footprint.Triangles[Index + (bCeiling ? 2 : 1)];
            Geometry.AddTriangle({Front[A], Front[B], Front[C]}, {UVs[A], UVs[B], UVs[C]});
            Geometry.AddTriangle({Back[A], Back[C], Back[B]}, {UVs[A], UVs[C], UVs[B]});
            FKConvexElem& Hull = Hulls.AddDefaulted_GetRef();
            for (const int32 Vertex : {A, B, C})
            {
                const FVector2D Point = Footprint.Vertices[Vertex] - Origin;
                Hull.VertexData.Emplace(Point, 0.0);
                Hull.VertexData.Emplace(Point, Thickness);
            }
            Hull.UpdateElemBox();
            for (const FIntPoint Edge : {FIntPoint(A,B), FIntPoint(B,C), FIntPoint(C,A)})
            {
                const FIntPoint Key(FMath::Min(Edge.X, Edge.Y), FMath::Max(Edge.X, Edge.Y));
                if (!Boundary.Remove(Key))
                {
                    Boundary.Add(Key, Edge);
                }
            }
        }
        for (const TPair<FIntPoint, FIntPoint>& Pair : Boundary)
        {
            const FIntPoint Edge = Pair.Value;
            Geometry.AddQuad(Front[Edge.Y], Front[Edge.X], Back[Edge.X], Back[Edge.Y]);
        }
        const FString Name = FString::Printf(TEXT("Sector_%03d_%s"), SectorIndex, bCeiling ? TEXT("Ceiling") : TEXT("Floor"));
        UStaticMesh* Mesh = BuildMesh(TEXT("SM_") + Name, Geometry, SurfaceMaterial, !bSky, MoveTemp(Hulls), 2);
        if (!Mesh)
        {
            return nullptr;
        }
        UStaticMeshComponent* Component = AddMesh(Actor, Mesh, Name, true, !bSky);
        Component->SetRelativeLocation(FVector(Origin, bCeiling ? Sector.CeilingHeight : Sector.FloorHeight));
        Component->SetVisibility(!bSky);
        Component->SetDefaultCustomPrimitiveDataVector4(0, FVector4(1.0,1.0,0.0,0.0));
        Actor.ApplyLight(*Component, FMath::Min<int32>(Sector.Light, 255), true);
        return Component;
    }

    bool Populate(ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output)
    {
        if (!BuildDoors(Map, Actor.Doors, Output))
        {
            return false;
        }
        TSet<int32> ReferencedSectors;
        for (const FWadLineDef& Line : Map.Lines)
        {
            for (int32 Side : Line.Side)
            {
                ReferencedSectors.Add(Map.GetSectorForSide(Side));
            }
        }
        Actor.Sectors.SetNum(Map.Sectors.Num());
        for (int32 Index = 0; Index < Map.Sectors.Num(); ++Index)
        {
            FAAWadNativeSector& Sector = Actor.Sectors[Index];
            FWadSector SourceSector = Map.Sectors[Index];
            Sector.Light = SourceSector.Light;
            if (!ReferencedSectors.Contains(Index))
            {
                // Unused records still occupy their original slot so script and sector indices remain stable.
                Output.Logf(TEXT("Retained unused WAD sector %d without mesh geometry."), Index);
                continue;
            }
            FDoomWadSectorFootprint Footprint;
            if (!UDoomWadLoader::GetLastWadSectorFootprint(Index, Footprint))
            {
                UE_LOG(LogTemp, Error, TEXT("Native WAD import could not triangulate sector %d."), Index);
                return false;
            }
            if (Footprint.bNormalizedOverlap)
            {
                Sector.RepairedBoundaryPoints.Reserve(Footprint.BoundaryEdges.Num() * 2);
                for (const FIntPoint& Edge : Footprint.BoundaryEdges)
                {
                    Sector.RepairedBoundaryPoints.Add(Footprint.Vertices[Edge.X]);
                    Sector.RepairedBoundaryPoints.Add(Footprint.Vertices[Edge.Y]);
                }
            }
            FString Floor;
            FString Ceiling;
            UDoomWadLoader::GetLastWadSectorTextureNames(Index, Floor, Ceiling);
            FBox2D Bounds(ForceInit);
            for (const FVector2D& Point : Footprint.Vertices)
            {
                Bounds += Point;
            }
            if (Actor.Doors.ContainsByPredicate([Index](const FAAWadNativeDoor& Door) { return Door.Sector == Index; }))
            {
                SourceSector.CeilingHeight = SourceSector.FloorHeight;
            }
            Sector.Floor = AddPlane(Actor, Index, Footprint, SourceSector, false, Floor, Bounds.GetCenter());
            Sector.Ceiling = AddPlane(Actor, Index, Footprint, SourceSector, true, Ceiling, Bounds.GetCenter());
            if (!Sector.Floor || !Sector.Ceiling)
            {
                return false;
            }
        }
        for (const FWadVertex& Vertex : Map.Vertices)
        {
            Actor.Vertices.Emplace(Vertex.X, Vertex.Y);
        }
        Actor.Sides.SetNum(Map.Sides.Num());
        for (int32 Index = 0; Index < Map.Sides.Num(); ++Index)
        {
            FAAWadNativeSide& Side = Actor.Sides[Index];
            Side.Sector = Map.GetSectorForSide(Index);
            FString Upper;
            FString Lower;
            FString Middle;
            FVector2D Offset;
            UDoomWadLoader::GetWadSideTextureNames(Map.Sides[Index], Upper, Lower, Middle, Offset);
            Side.Textures = {Lower, Middle, Upper};
            Side.TextureOffset = FIntPoint(Offset.X, Offset.Y);
            Side.Bands.SetNum(3);
        }
        for (const FWadLineDef& Line : Map.Lines)
        {
            FAAWadNativeLine& Entry = Actor.Lines.AddDefaulted_GetRef();
            Entry.Endpoints = FIntPoint(Line.From, Line.To);
            Entry.Sides = FIntPoint(Line.Side[0], Line.Side[1]);
            Entry.Flags = Line.Flags;
            const bool bTwoSided = (Line.Flags & TwoSidedLine) != 0
                && Map.GetSectorForSide(Line.Side[0]) != INDEX_NONE && Map.GetSectorForSide(Line.Side[1]) != INDEX_NONE;
            for (const int32 SideId : Line.Side)
            {
                if (!Actor.Sides.IsValidIndex(SideId) || Actor.Sides[SideId].Sector == INDEX_NONE)
                {
                    continue;
                }
                FAAWadNativeSide& Side = Actor.Sides[SideId];
                for (int32 Band = 0; Band < Side.Bands.Num(); ++Band)
                {
                    const bool bMiddle = Band == uint8(EWadWallBand::Middle);
                    if (Side.Bands[Band] || (!bMiddle && !bTwoSided) || !HasTexture(Side.Textures[Band]))
                    {
                        continue;
                    }
                    const EWadWallBlend Blend = bMiddle && bTwoSided
                        ? ((Line.Flags & 0x0020) != 0 ? EWadWallBlend::Translucent : EWadWallBlend::Masked)
                        : EWadWallBlend::Opaque;
                    const FString Name = FString::Printf(TEXT("Side_%04d_%d"), SideId, Band);
                    UStaticMeshComponent* Mesh = AddMesh(Actor, WallMeshes[uint8(Blend)], Name, false,
                        Blend == EWadWallBlend::Opaque, Material(Side.Textures[Band], Blend));
                    Mesh->SetVisibility(false);
                    Actor.ApplyLight(*Mesh, FMath::Min<int32>(Map.Sectors[Side.Sector].Light, 255), true);
                    Side.Bands[Band] = Mesh;
                }
            }
        }
        FAssetCompilingManager::Get().FinishAllCompilation();
        Actor.RegisterAllComponents();
        for (int32 Index = 0; Index < Actor.Lines.Num(); ++Index)
        {
            Actor.UpdateLine(Index, true);
        }
        return !bAssetError;
    }

    bool RefreshMissingMaterials(ANativeWadLevel& Actor, const FDoomWadMapData& Map, FOutputDevice& Output,
        int32& ChangedComponents)
    {
        const TCHAR* Names[] = {TEXT("Opaque"), TEXT("Masked"), TEXT("Translucent")};
        for (uint8 Blend = 0; Blend < UE_ARRAY_COUNT(Names); ++Blend)
        {
            const FString Name = FString(TEXT("M_AANative")) + Names[Blend];
            Parents[Blend] = LoadObject<UMaterialInterface>(nullptr,
                *(FString(TEXT("/Game/AAReview/")) + Name + TEXT(".") + Name));
            if (!Parents[Blend]) { return false; }
        }
        if (!HasWadSurfaceTexture(TEXT("DRK42")))
        {
            Output.Log(TEXT("Cannot refresh missing surfaces without the original DRK42 fallback picture."));
            return false;
        }
        TSet<FString> Reported;
        const auto Refresh = [&](UStaticMeshComponent* Component, const FString& Name, EWadWallBlend Blend)
        {
            // Touch neither valid authored textures (including editor overrides),
            // nor empty/no-wall markers and separately rendered sky ceilings.
            if (!Component || !HasTexture(Name) || HasWadSurfaceTexture(Name)) { return true; }
            UStaticMesh* Mesh = Component->GetStaticMesh();
            const int32 Slot = Mesh ? Mesh->GetStaticMaterials().IndexOfByPredicate(
                [](const FStaticMaterial& Entry) { return Entry.MaterialSlotName == SurfaceSlot; }) : INDEX_NONE;
            if (Slot == INDEX_NONE)
            {
                Output.Logf(TEXT("Missing generated Surface slot on %s; left its materials unchanged."), *Component->GetPathName());
                return false;
            }
            UMaterialInterface* Fallback = Material(Name, Blend);
            if (!Fallback || bAssetError) { return false; }
            if (Component->GetMaterial(Slot) != Fallback)
            {
                Component->Modify();
                // A per-component surface override leaves the shared mesh, its
                // LightingShell slot, UVs, collision and all transforms untouched.
                Component->SetMaterial(Slot, Fallback);
                ++ChangedComponents;
            }
            if (!Reported.Contains(Name))
            {
                Output.Logf(TEXT("Missing authored texture %s uses source PictureLock fallback DRK42 in %s."),
                    *Name, *Actor.GetOutermost()->GetName());
                Reported.Add(Name);
            }
            return true;
        };
        for (int32 Sector = 0; Sector < Actor.Sectors.Num(); ++Sector)
        {
            FString Floor, Ceiling;
            UDoomWadLoader::GetLastWadSectorTextureNames(Sector, Floor, Ceiling);
            if (!Refresh(Actor.Sectors[Sector].Floor, Floor, EWadWallBlend::Opaque)
                || !Refresh(Actor.Sectors[Sector].Ceiling, Ceiling, EWadWallBlend::Opaque)) { return false; }
        }
        for (const FWadLineDef& Line : Map.Lines)
        {
            const bool bTwoSided = (Line.Flags & TwoSidedLine) != 0
                && Map.GetSectorForSide(Line.Side[0]) != INDEX_NONE && Map.GetSectorForSide(Line.Side[1]) != INDEX_NONE;
            for (const int32 SideIndex : Line.Side)
            {
                if (!Actor.Sides.IsValidIndex(SideIndex)) { continue; }
                const FAAWadNativeSide& Side = Actor.Sides[SideIndex];
                for (int32 Band = 0; Band < Side.Bands.Num(); ++Band)
                {
                    if (!Side.Textures.IsValidIndex(Band)) { continue; }
                    const EWadWallBlend Blend = Band == uint8(EWadWallBand::Middle) && bTwoSided
                        ? ((Line.Flags & 0x0020) != 0 ? EWadWallBlend::Translucent : EWadWallBlend::Masked)
                        : EWadWallBlend::Opaque;
                    if (!Refresh(Side.Bands[Band], Side.Textures[Band], Blend)) { return false; }
                }
            }
        }
        return !bAssetError;
    }
};

bool SaveNativeWadDoors(UWorld* World, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!World || World->WorldType != EWorldType::Editor || !Map || !World->GetOutermost()->GetName().StartsWith(TEXT("/Game/")))
    {
        Output.Log(TEXT("Door updates require a loaded source map and an open native editor level."));
        return false;
    }
    return FAAWadNativeImport::UpdateSavedDoors(*World, *Map, Output);
}

bool SaveNativeWadGameplay(UWorld* World, const FString& WadPath, FOutputDevice& Output, bool bPickupsOnly)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!World || World->WorldType != EWorldType::Editor || !Map || !World->GetOutermost()->GetName().StartsWith(TEXT("/Game/")))
    {
        return false;
    }
    ANativeWadLevel* Actor = FAAWadNativeImport::FindMatchingLevel(*World, *Map);
    if (!Actor)
    {
        return false;
    }
    FAAWadNativeImport Import;
    Import.AssetRoot = World->GetOutermost()->GetName() + TEXT("_Assets");
    if (bPickupsOnly)
    {
        if (!FPaths::GetBaseFilename(WadPath).Equals(TEXT("L151"), ESearchCase::IgnoreCase))
        {
            Output.Log(TEXT("The Pickups update is supported for L151."));
            return false;
        }
        if (!Import.InstallL151Key(*World, *Actor, *Map, Output))
        {
            return false;
        }
    }
    else if (!Import.InstallGameplay(*World, *Actor, *Map, WadPath, Output))
    {
        return false;
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    {
        if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension()))
        {
            return false;
        }
    }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension()))
    {
        return false;
    }
    Output.Logf(TEXT("Saved WAD gameplay settings in %s."), *World->GetOutermost()->GetName());
    return true;
}

bool SaveNativeWadItems(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    {
        Output.Log(TEXT("Authored item import needs a source WAD and an existing native map."));
        return false;
    }
    const FString ObjectPath = MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage);
    UWorld* World = LoadObject<UWorld>(nullptr, *ObjectPath);
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    {
        Output.Logf(TEXT("No matching native editor level in %s."), *MapPackage);
        return false;
    }
    FAAWadNativeImport Import;
    if (!Import.InstallAuthoredItems(*World, *Level, *Map, Output))
    {
        return false;
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    {
        if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension()))
        {
            return false;
        }
    }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension()))
    {
        return false;
    }
    Output.Logf(TEXT("Saved authored inventory items in %s."), *MapPackage);
    return true;
}

bool SaveNativeWadItemRules(FOutputDevice& Output)
{
    auto* Catalog = LoadObject<UNativeWadHudData>(nullptr, UNativeWadHudData::ObjectPath);
    if (!Catalog)
    {
        return false;
    }
    if (!ReadWadStartingEquipment(Catalog->StartingEquipment, Output))
    {
        Output.Log(TEXT("Could not import all eleven original starting inventories."));
        return false;
    }
    TSet<int32> Types;
    // Every loaded ammunition kind must be representable as a world quiver on death,
    // including kinds absent from authored pickups and shop stock.
    TSet<int32> DeathQuiverTypes;
    for (const auto& Ammo : NativeWadRules::CrossbowAmmo) { Types.Add(Ammo.Quiver); DeathQuiverTypes.Add(Ammo.Quiver); }
    Types.Add(NativeWadRules::StartingWaterGourd);
    Types.Add(234); // Original electric mace, also used by the ready/unready review.
    // Every branch of the restored ordinary creature treasure tables needs saved
    // rules and world art, including full packed equipment identities absent from shops.
    const TSet<int32> OrdinaryTreasureTypes{100, 101, 102, 104, 105, 106, 144, 145, 147, 202, 204, 362, 373,
        103, 234, 415, 416, 417, 708, 709, 710, 711, 818, 822, 825, 908, 20684, 21184, 21185, 21186, 21187, 32968, 12492, 12996, 12997, 12998, 12999, 37067};
    for (const int32 Type : OrdinaryTreasureTypes) { Types.Add(Type); }
    for (const int32 Type : {244, 350, 351, 373, 823}) { Types.Add(Type); } // Source identification scrolls and the accessory-data journal object.
    // Non-shop equipment still needs saved art and rules for normal use and restoration.
    const TSet<int32> CreatedItemTypes{833, 298, 822}; // SPL00086/87/90 ordinary created inventory objects.
    Types.Append(CreatedItemTypes);
    const TSet<int32> DangerousItemTypes{825, 826, 827, 907}; // Typed USE/READY owners need rules and ordinary death-drop art.
    Types.Append(DangerousItemTypes);
    const TSet<int32> UtilityItemTypes{60,117,143,359,369,378,384,401,956,4092};
    Types.Append(UtilityItemTypes); // Include original non-shop utility and GET-only objects.
    for (const int32 Type : {411, 417, 418, 419, 432, 435, 604, 610, 612, 614, 615, 712, 954, 37569, 37573, 41669, 45765}) { Types.Add(Type); }
    for (const int32 Type : {352, 353, 606, 607, 616, 617, 618})
    {
        Types.Add(Type); // Source protection scrolls and amulets are not all sold in Town.
    }
    for (const int32 Type : {900, 901, 902, 903, 904, 905, 906, 907, 908, 909, 910, 911, 912, 913, 914, 915, 916, 917, 918, 919, 920})
    {
        Types.Add(Type); // Include source projectile wands absent from ordinary shop stock.
    }
    for (const int32 Type : NativeWadRules::StartingFoods)
    {
        Types.Add(Type);
    }
    for (const FWadStartingEquipment& Entry : Catalog->StartingEquipment)
    {
        for (const int32 Type : Entry.Items)
        {
            Types.Add(Type);
        }
    }
    for (const auto& [Type, Icon] : Catalog->Items)
    {
        Types.Add(Type);
    }
    for (int32 Type = 100; Type <= 107; ++Type)
    {
        Types.Add(Type);
    }
    TMap<int32, int32> Stock;
    for (const bool bBank : {false, true})
    {
        if (!ReadWadShopStock(bBank, Stock, Output))
        {
            return false;
        }
        for (const auto& [Type, Tier] : Stock)
        {
            Types.Add(Type);
        }
    }
    TMap<int32, FWadAuthoredItem> Items;
    if (!ReadWadAuthoredItems(Types, Items, Output))
    {
        return false;
    }
    int32 Consumables = 0;
    int32 Weapons = 0;
    int32 Armor = 0;
    FAAWadNativeImport Import;
    Import.AssetRoot = TEXT("/Game/WadInterface/Inventory");
    auto LoadOrImportProjectile = [&Import](const FString& Name)
    {
        FWadArtRequest Request;if(!ReadWadSharedProjectileArtRequest(Name,Request)){return static_cast<UMaterialInterface*>(nullptr);}
        const FString Package = Import.AssetRoot / TEXT("Things/M_") + Name;
        const FString Object = Package + TEXT(".M_") + Name;
        return FPackageName::DoesPackageExist(Package)
            ? LoadObject<UMaterialInterface>(nullptr, *Object) : Import.SpriteMaterialRequest(Request);
    };
    Catalog->PlasmaProjectile = LoadOrImportProjectile(TEXT("PlasmaProjectile"));
    if (!Catalog->PlasmaProjectile)
    {
        Output.Log(TEXT("Could not load the wand's plasma projectile art."));
        return false;
    }
    for (const NativeWadRules::FWadAmmo& Ammo : NativeWadRules::CrossbowAmmo)
    {
        const FString Name = FString::Printf(TEXT("Ammo%d"), Ammo.Missile);
        UMaterialInterface* Material = LoadOrImportProjectile(Name);
        if (!Material)
        {
            Output.Logf(TEXT("Could not import crossbow missile %d."), Ammo.Missile);
            return false;
        }
        Catalog->AmmoProjectiles.Add(Ammo.Missile, Material);
    }
    for (const NativeWadRules::FWadWandProjectile& Projectile : NativeWadRules::WandProjectiles)
    {
        if (Projectile.Type == 4017)
        {
            continue;
        }
        const FString Name = FString::Printf(TEXT("Wand%d"), Projectile.Type);
        UMaterialInterface* Material = LoadOrImportProjectile(Name);
        if (!Material)
        {
            Output.Logf(TEXT("Could not import wand missile %d."), Projectile.Type);
            return false;
        }
        Catalog->WandProjectileMaterials.Add(Projectile.Type, Material);
    }
    for (const auto& [Type, Item] : Items)
    {
        FWadArtRequest ItemArt;if(!ReadWadItemArtRequest(Type,Item.Picture,ItemArt,Output)){return false;}
        if (!Catalog->Items.Contains(Type))
        {
            const FString Name = Item.AssetName();
            const FString ImagePackage = Import.AssetRoot / TEXT("Things/T_") + Name;
            const FString ImagePath = ImagePackage + TEXT(".T_") + Name;
            UTexture2D* Image = FindObject<UTexture2D>(nullptr, *ImagePath);
            if (!Image && FPackageName::DoesPackageExist(ImagePackage))
            {
                Image = LoadObject<UTexture2D>(nullptr, *ImagePath);
            }
            if (!Image){Image=Import.InterfaceIcon(Name,Item.Picture,Item.ColorTable,Type);}
            if (!Image)
            {
                Output.Logf(TEXT("Could not import the shop item icon %d."), Type);
                return false;
            }
            Catalog->Items.Add(Type, Image);
            Catalog->ItemWeights.Add(Type, Item.Weight);
        }
        FWadInventoryDetails& Details = Catalog->ItemDetails.Add(Type, Item.Details);
        Details.WorldRadius = Item.Radius;
        const FString MaterialPackage = Item.WorldMaterialPackage();
        const FString MaterialPath = MaterialPackage + TEXT(".") + FPackageName::GetShortName(MaterialPackage);
        if ((Type>=4096 || NativeWadRules::CoinValueCopper(Type) > 0 || Type == 350 || Type == 351 || Type == 373 || Type == NativeWadRules::OrbOfDefense || OrdinaryTreasureTypes.Contains(Type) || CreatedItemTypes.Contains(Type) || DangerousItemTypes.Contains(Type) || UtilityItemTypes.Contains(Type) || DeathQuiverTypes.Contains(Type))
            && !FindObject<UMaterialInterface>(nullptr, *MaterialPath)
            && !FPackageName::DoesPackageExist(MaterialPackage) && !Import.SpriteMaterialRequest(ItemArt))
        {
            Output.Logf(TEXT("Could not import the world art for source item %d."), Type);
            return false;
        }
        if (FindObject<UMaterialInterface>(nullptr, *MaterialPath) || FPackageName::DoesPackageExist(MaterialPackage))
        {
            Details.WorldMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(MaterialPath));
        }
        const UTexture2D* Icon = Catalog->Items.FindRef(Type);
        if (Icon)
        {
            Details.SpriteSize = FIntPoint(int32(Icon->Source.GetSizeX()), int32(Icon->Source.GetSizeY()));
        }
        Consumables += Details.bUsable;
        Weapons += Details.HitFrame > 0;
        Armor += Details.ArmorSlot != INDEX_NONE && Details.ArmorValue > 0;
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    {
        if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension()))
        {
            return false;
        }
    }
    Catalog->MarkPackageDirty();
    const FString SourceMaps = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe");
    TArray<FString> MapInfoFiles;
    IFileManager::Get().FindFiles(MapInfoFiles, *(SourceMaps / TEXT("L*.I")), true, false);
    Catalog->MusicByMap.Reset();
    for (const FString& File : MapInfoFiles)
    {
        FString Contents;
        if (!FFileHelper::LoadFileToString(Contents, *(SourceMaps / File)))
        {
            continue;
        }
        TArray<FString> Fields;
        Contents.ParseIntoArrayWS(Fields);
        if (Fields.IsEmpty())
        {
            continue;
        }
        const FString Track = FPaths::GetBaseFilename(Fields[0]).ToUpper();
        const FString Package = TEXT("/Game/WadInterface/Music/") + Track;
        if (FPackageName::DoesPackageExist(Package))
        {
            Catalog->MusicByMap.Add(FName(*FPaths::GetBaseFilename(File)),
                TSoftObjectPtr<USoundWave>(FSoftObjectPath(Package + TEXT(".") + Track)));
        }
    }
    Output.Logf(TEXT("Identified authored music for %d levels."), Catalog->MusicByMap.Num());
    if (!NativeWadItemFeedback::ImportCatalog(*Catalog,Output)
        || !NativeWadSpellFeedback::ImportCatalogSamples(*Catalog,Output)) { return false; }
    if (!SaveAsset(*Catalog, *FPackageName::GetAssetPackageExtension()))
    {
        return false;
    }
    Output.Logf(TEXT("Saved WAD inventory rules for %d types, with %d consumables, %d melee weapons, and %d armor entries."),
        Items.Num(), Consumables, Weapons, Armor);
    return true;
}

bool RefreshNativeWadSurfaces(const FString& MapPackage, FOutputDevice& Output)
{
    if (!MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    {
        Output.Log(TEXT("Usage: AA.RefreshNativeWadSurfaces </Game/MapPackage>"));
        return false;
    }
    const FString MeshRoot = MapPackage + TEXT("_Assets/Meshes");
    const FString OpaqueWall = TEXT("SM_Wall_Opaque");
    if (!FPackageName::DoesPackageExist(MeshRoot / OpaqueWall))
    {
        Output.Logf(TEXT("%s has no generated native WAD wall mesh."), *MapPackage);
        return false;
    }
    TArray<FString> MeshFiles;
    const FString Extension = FPackageName::GetAssetPackageExtension();
    const FString Pattern = FPackageName::LongPackageNameToFilename(MeshRoot) / (TEXT("SM_Sector_*") + Extension);
    IFileManager::Get().FindFiles(MeshFiles, *Pattern, true, false);
    if (MeshFiles.IsEmpty())
    {
        return false;
    }
    MeshFiles.Add(OpaqueWall + Extension);

    UMaterial* Shell = LoadOrCreateLightingShell();
    if (!Shell || (Shell->GetOutermost()->IsDirty() && !SaveAsset(*Shell, *Extension)))
    {
        return false;
    }
    TArray<UStaticMesh*> ChangedMeshes;
    for (const FString& File : MeshFiles)
    {
        const FString Name = FPaths::GetBaseFilename(File);
        const FString ObjectPath = MeshRoot / (Name + TEXT(".") + Name);
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath);
        if (!Mesh)
        {
            return false;
        }
        FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
        const auto& Materials = Mesh->GetStaticMaterials();
        if (Materials.IsValidIndex(1) && Materials[1].MaterialSlotName == ShellSlot && Materials[1].MaterialInterface == Shell)
        {
            continue;
        }
        FMeshDescription* Geometry = Mesh->GetMeshDescription(0);
        if (!Geometry || !SplitLightingShell(*Mesh, *Geometry, Name == OpaqueWall ? 1 : 2, *Shell))
        {
            Output.Logf(TEXT("Could not split the generated lighting shell for %s."), *ObjectPath);
            return false;
        }
        Mesh->CommitMeshDescription(0);
        Mesh->Build(false);
        Mesh->MarkPackageDirty();
        ChangedMeshes.Add(Mesh);
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UStaticMesh* Mesh : ChangedMeshes)
    {
        if (!SaveAsset(*Mesh, *Extension))
        {
            return false;
        }
    }
    Output.Logf(TEXT("Refreshed %d of %d native WAD surface meshes for %s."),
        ChangedMeshes.Num(), MeshFiles.Num(), *MapPackage);
    return true;
}

namespace
{
    bool ReadTownQuest(const FString& Path, FWadTownQuest& Quest)
    {
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToStringArray(Lines, *Path))
        {
            return false;
        }
        TMap<FString, FString> Fields;
        FString Section;
        for (const FString& Line : Lines)
        {
            if (Line.StartsWith(TEXT("[")) && Line.EndsWith(TEXT("]")))
            {
                Section = Line.Mid(1, Line.Len() - 2).ToLower();
                continue;
            }
            FString Key, Value;
            if (!Line.Split(TEXT("="), &Key, &Value) || Key.TrimStart().StartsWith(TEXT("#")))
            {
                continue;
            }
            // The original INI reader joins repeated keys and uses underscores to preserve spaces.
            if (Value.StartsWith(TEXT(" ")))
            {
                Value.RemoveAt(0);
            }
            Value.ReplaceInline(TEXT("_"), TEXT(" "));
            Value.ReplaceInline(TEXT("\\r"), TEXT("\n"));
            Value.ReplaceInline(TEXT("\\n"), TEXT("\n"));
            Value.ReplaceInline(TEXT("\\t"), TEXT("\t"));
            Fields.FindOrAdd(Section + TEXT(".") + Key.TrimStartAndEnd().ToLower()) += Value;
        }
        Quest.Title = Fields.FindRef(TEXT("main.title"));
        Quest.Goal = Fields.FindRef(TEXT("main.goal"));
        Quest.Description = Fields.FindRef(TEXT("main.description"));
        Quest.NotesHeading = Fields.FindRef(TEXT("main.description2"));
        Quest.Dialogue = Fields.FindRef(TEXT("main.dialogue"));
        Quest.Success = Fields.FindRef(TEXT("success.description"));
        Quest.Failure = Fields.FindRef(TEXT("failure.description"));
        Quest.TurnInMessage = Fields.FindRef(TEXT("main.keepobjtext"));
        Quest.GoldMessage = Fields.FindRef(TEXT("main.rewardgoldtext"));
        Quest.QuestItem = FCString::Atoi(*Fields.FindRef(TEXT("main.questobj")));
        Quest.Gold = FCString::Atoi(*Fields.FindRef(TEXT("main.gold")));
        Quest.Experience = FCString::Atoi(*Fields.FindRef(TEXT("main.experience")));
        Quest.bKeepItem = !Fields.FindRef(TEXT("main.keepobj")).Equals(TEXT("FALSE"), ESearchCase::IgnoreCase);
        const int32 Count = FCString::Atoi(*Fields.FindRef(TEXT("main.nummaps")));
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            const FString Map = FString::Printf(TEXT("map%d."), Index);
            const int32 Number = FCString::Atoi(*Fields.FindRef(Map + TEXT("mapnumber")));
            if (Number <= 0)
            {
                return false;
            }
            Quest.Maps.Add(Number);
            Quest.MapNotes.Add(Fields.FindRef(Map + TEXT("description")));
        }
        return !Quest.Title.IsEmpty() && !Quest.Maps.IsEmpty()
            && Quest.Maps[0] == FCString::Atoi(*Fields.FindRef(TEXT("main.firstmap")));
    }

    UTexture2D* SaveInterfaceTexture(FAAWadNativeImport& Import, const TCHAR* Folder, const FString& Name,
        FIntPoint Size, const TArray<FColor>& Pixels)
    {
        UTexture2D* Texture = Import.FindOrCreateAsset<UTexture2D>(Folder, TEXT("T_") + Name);
        if (Texture)
        {
            Texture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
            Texture->CompressionSettings = TC_EditorIcon;
            Texture->MipGenSettings = TMGS_NoMipmaps;
            Texture->Filter = TF_Nearest;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;
            Texture->SRGB = true;
            Texture->PostEditChange();
            Import.QueueSave(*Texture);
        }
        return Texture;
    }

    bool ImportInterfaceFont(FAAWadNativeImport& Import, const TCHAR* Folder, const FString& Source, const TCHAR* Name, FWadTownFont& Out)
    {
        constexpr int32 Header = 5;
        constexpr int32 Glyphs = 256;
        constexpr int32 Columns = 16;
        constexpr int32 Width = Columns * 8;
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *(Source / Name + TEXT(".FNT"))) || Bytes.Num() < Header + Glyphs
            || Bytes[0] != 'F' || Bytes[1] != 'o' || Bytes[2] != 'n' || Bytes[3] != 0)
        {
            return false;
        }
        Out.Height = Bytes[4];
        if (Out.Height <= 0 || Bytes.Num() != Header + Glyphs * (Out.Height + 1))
        {
            return false;
        }
        Out.Widths.Reset();
        Out.Widths.Append(Bytes.GetData() + Header, Glyphs);
        TArray<FColor> Pixels;
        Pixels.Init(FColor(255, 255, 255, 0), Width * Columns * Out.Height);
        for (int32 Glyph = 0; Glyph < Glyphs; ++Glyph)
        {
            const int32 Start = (Glyph % Columns) * 8 + (Glyph / Columns) * Out.Height * Width;
            for (int32 Row = 0; Row < Out.Height; ++Row)
            {
                const uint8 Bits = Bytes[Header + Glyphs + Glyph * Out.Height + Row];
                for (int32 Col = 0; Col < 8; ++Col)
                {
                    Pixels[Start + Row * Width + Col].A = (Bits & (0x80 >> Col)) ? 255 : 0;
                }
            }
        }
        Out.Atlas = SaveInterfaceTexture(Import, Folder, Name, FIntPoint(Width, Columns * Out.Height), Pixels);
        return Out.Atlas != nullptr;
    }

    bool ImportCharacterFrontend(FAAWadNativeImport& Import, UNativeWadTownData& Content, FOutputDevice& Output)
    {
        TArray<FString> Pictures = {
            TEXT("UI/LOGON/LOGON_BK"), TEXT("UI/LOGON/LOGON_B3"), TEXT("UI/LOGON/LOGON_B4"),
            TEXT("UI/LOGON/LOGON_B5"), TEXT("UI/LOGON/LOGON_B6"), TEXT("UI/CREATEC/CRC_BACK"),
            TEXT("UI/CREATEC/CRC_LST"), TEXT("UI/CREATEC/CRC_NXT"), TEXT("UI/CREATEC/CRC_ACC"),
            TEXT("UI/CREATEC/CRC_CNC"), TEXT("UI/LOADC/LOADC_BK"), TEXT("UI/LOADC/LOADC_B1"),
            TEXT("UI/LOADC/LOADC_B2"), TEXT("UI/LOADC/LOADC_B3"),
            TEXT("UI/PROMPT/PMPTSTRN"), TEXT("UI/PROMPT/PMPTBOOL"), TEXT("UI/PROMPT/PMPTMESG"), TEXT("UI/PROMPT/YES"), TEXT("UI/PROMPT/NO")};
        for (int32 I=0; I<11; ++I) { Pictures.Add(FString::Printf(TEXT("UI/CREATEC/CHAR%02d"), I)); }
        for (const FString& Source : Pictures)
        {
            FIntPoint Size; TArray<FColor> Pixels;
            if (!LoadWadInterfacePicture(Source, Size, Pixels)) { Output.Logf(TEXT("Missing original character art %s"), *Source); return false; }
            const FString Name=FPaths::GetCleanFilename(Source);
            UTexture2D* Texture=SaveInterfaceTexture(Import,TEXT("Town"),Name,Size,Pixels);
            if (!Texture) { return false; }
            Content.Pictures.Add(FName(*Name),Texture);
        }
        const FString Original=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
        Content.CharacterDescriptions.Reset();
        for (int32 I=0; I<11; ++I)
        {
            FString Description;
            if (!FFileHelper::LoadFileToString(Description,*(Original/FString::Printf(TEXT("Resources/ArtFinal/UI/CREATEC/DESC%02d.TXT"),I)))) { return false; }
            Content.CharacterDescriptions.Add(Description);
        }
        FString Stats;
        if (!FFileHelper::LoadFileToString(Stats,*(Original/TEXT("Source/STATS.C")))) { return false; }
        const int32 Begin=Stats.Find(TEXT("const T_byte8 *G_statsLevelTitles"));
        const int32 End=Stats.Find(TEXT("};"),ESearchCase::CaseSensitive,ESearchDir::FromStart,Begin);
        if (Begin==INDEX_NONE || End==INDEX_NONE) { return false; }
        Content.CharacterTitles.Reset();
        for (int32 I=Begin; I<End; ++I)
        {
            if (Stats[I] != TCHAR('"')) { continue; }
            const int32 Start=++I;
            while (I<End && Stats[I] != TCHAR('"')) { ++I; }
            Content.CharacterTitles.Add(Stats.Mid(Start,I-Start));
        }
        if (Content.CharacterTitles.Num()!=220) { Output.Logf(TEXT("Expected 220 source character titles, got %d"),Content.CharacterTitles.Num()); return false; }
        if (!ImportWadCharacterMiniatureArt(Content,Output)) { return false; }
        Import.QueueSave(Content);
        return true;
    }

    UNativeWadTownData* ImportTownContent(FAAWadNativeImport& Import, FOutputDevice& Output)
    {
        const FString Original = FPaths::ProjectDir() / TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor");
        UNativeWadTownData* Content = Import.FindOrCreateAsset<UNativeWadTownData>(TEXT("Town"), TEXT("TownData"));
        if (!Content || !LoadWadInterfacePalette(Content->Palette))
        {
            return nullptr;
        }
        Content->Quests.Reset();
        for (int32 Index = 0; ; ++Index)
        {
            const FString File = Original / FString::Printf(TEXT("Exe/MAPDESC/QUEST%d.INI"), Index);
            if (!FPaths::FileExists(File))
            {
                break;
            }
            if (!ReadTownQuest(File, Content->Quests.AddDefaulted_GetRef()))
            {
                Output.Logf(TEXT("Could not read the town quest %s."), *File);
                return nullptr;
            }
        }
        const TCHAR* Pictures[] = {
            TEXT("UI/3DUI/MAINBACK"), TEXT("UI/TOWN/TWNBACK2"), TEXT("UI/TOWN/QUEST"), TEXT("UI/TOWN/INN"),
            TEXT("UI/TOWN/STORE"), TEXT("UI/TOWN/BANK"), TEXT("UI/TOWN/LAST"), TEXT("UI/TOWN/NEXT"),
            TEXT("UI/TOWN/BLOCK"), TEXT("UI/TOWN/SB2"), TEXT("UI/COMMON/UPARROW"), TEXT("UI/COMMON/DNARROW"),
            TEXT("UI/PROMPT/PMPTBULL"), TEXT("UI/PROMPT/BULLSB"), TEXT("UI/PROMPT/DLGBACK"), TEXT("UI/PROMPT/DLGSB"),
            TEXT("UI/PROMPT/BULLUP"), TEXT("UI/PROMPT/BULLDN"), TEXT("UI/PROMPT/OK"), TEXT("UI/PROMPT/ACCEPT"), TEXT("UI/PROMPT/CANCEL"),
            TEXT("UI/STORE/STORBACK"), TEXT("UI/BANK/BANKBACK"), TEXT("UI/COMMON/LTARROW"), TEXT("UI/COMMON/RTARROW"),
            TEXT("UI/INN/INNBACK"), TEXT("UI/INN/ROOMBTN1"), TEXT("UI/INN/ROOMBTN2"), TEXT("UI/INN/ROOMBTN3"), TEXT("UI/INN/ROOMBTN4"),
            TEXT("UI/COMMON/CLOSEWIN"), TEXT("UI/3DUI/CLOSEDBA"), TEXT("UI/3DUI/EQPBAR"),
            TEXT("UI/3DUI/2EQBUTN"), TEXT("UI/3DUI/2INVBUTN"),
        };
        Content->Pictures.Reset();
        FIntPoint Size;
        TArray<FColor> Pixels;
        const auto AddPicture = [&](const FString& Name)
        {
            UTexture2D* Texture = SaveInterfaceTexture(Import, TEXT("Town"), Name, Size, Pixels);
            if (Texture)
            {
                Content->Pictures.Add(FName(*Name), Texture);
            }
            return Texture != nullptr;
        };
        for (const TCHAR* Picture : Pictures)
        {
            if (!LoadWadInterfacePicture(Picture, Size, Pixels) || !AddPicture(FPaths::GetCleanFilename(Picture)))
            {
                Output.Logf(TEXT("Could not import the town graphic %s."), Picture);
                return nullptr;
            }
        }
        if (!ReadWadShopStock(false, Content->StoreStock, Output) || !ReadWadShopStock(true, Content->BankStock, Output))
        {
            return nullptr;
        }
        const TPair<int32, const TCHAR*> QuestItems[] = {
            {957, TEXT("BOOK/BOOK.CPC")}, {958, TEXT("NECKLACE/NECKLACE.CPC")}, {954, TEXT("ORB5/ORB5.CPC")},
            {955, TEXT("ORB6/ORB6.CPC")}, {380, TEXT("SCRL8/SCRL8.CPC")}, {918, TEXT("WAND18/WAND18.CPC")}, {956, TEXT("ORB7/ORB7.CPC")},
        };
        for (const auto& [Type, Sprite] : QuestItems)
        {
            if (!LoadWadSprite(Sprite, Size, Pixels) || !AddPicture(FString::Printf(TEXT("QuestItem%d"), Type)))
            {
                Output.Logf(TEXT("Could not import the town quest item %s."), Sprite);
                return nullptr;
            }
        }
        const FString Fonts = Original / TEXT("Resources/ArtFinal/FONTS");
        if (Content->Quests.IsEmpty() || !ImportInterfaceFont(Import, TEXT("Town"), Fonts, TEXT("MEDIUM"), Content->Medium)
            || !ImportInterfaceFont(Import, TEXT("Town"), Fonts, TEXT("TINY"), Content->Tiny))
        {
            Output.Log(TEXT("Town needs the authored quest data and original fonts."));
            return nullptr;
        }
        if (!ImportCharacterFrontend(Import,*Content,Output)) { return nullptr; }
        Import.QueueSave(*Content);
        Output.Logf(TEXT("Imported %d quests, %d original town graphics and both bitmap fonts."),
            Content->Quests.Num(), Content->Pictures.Num());
        return Content;
    }
}

bool SaveNativeWadHud(FOutputDevice& Output)
{
    constexpr const TCHAR* Folder = TEXT("Graphics");
    FAAWadNativeImport Import;
    Import.AssetRoot = TEXT("/Game/WadInterface");
    auto* Data = Import.FindOrCreateAsset<UNativeWadHudData>(Folder, TEXT("ClassicHud"));
    const FString Fonts = FPaths::ProjectDir() /
        TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/FONTS");
    if (!Data || !LoadWadInterfacePalette(Data->Palette)
        || !ImportInterfaceFont(Import, Folder, Fonts, TEXT("TINY"), Data->Tiny)
        || !ImportInterfaceFont(Import, Folder, Fonts, TEXT("MEDIUM"), Data->Medium))
    {
        return false;
    }
    const FString CreatureDirectory = FPaths::ProjectDir() /
        TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/CREDESC");
    TArray<FString> CreatureFiles;
    IFileManager::Get().FindFiles(CreatureFiles, *(CreatureDirectory / TEXT("DES*.TXT")), true, false);
    Data->CreatureDescriptions.Reset();
    for (const FString& File : CreatureFiles)
    {
        const FString Stem = FPaths::GetBaseFilename(File);
        const FString Digits = Stem.Mid(3);
        if (!Stem.StartsWith(TEXT("DES")) || Digits.Len() != 5 || !Digits.IsNumeric()) { continue; }
        FString Source;
        FWadCreatureDescription Description;
        if (!FFileHelper::LoadFileToString(Source, *(CreatureDirectory / File))
            || !NativeWadLook::ParseDescription(Source, Description) || Description.Name.IsEmpty())
        {
            Output.Logf(TEXT("Could not import the source creature description %s."), *File);
            return false;
        }
        Data->CreatureDescriptions.Add(FCString::Atoi(*Digits), MoveTemp(Description));
    }
    if (Data->CreatureDescriptions.IsEmpty())
    {
        Output.Log(TEXT("No original creature descriptions were available for the Look form."));
        return false;
    }
    Output.Logf(TEXT("Imported %d source creature descriptions for the classic Look form."), Data->CreatureDescriptions.Num());
    const FString JournalDirectory = FPaths::ProjectDir() /
        TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/UI/NOTES");
    TArray<FString> JournalFiles;
    IFileManager::Get().FindFiles(JournalFiles, *(JournalDirectory / TEXT("NOTE*")), true, false);
    JournalFiles.Sort();
    Data->JournalPageCatalog.Reset();
    for (const FString& File : JournalFiles)
    {
        int32 PageId = INDEX_NONE;
        if (!NativeWadPickupMetadata::ParseJournalPageName(File, PageId)) { continue; }
        FIntPoint PageSize;
        TArray<FColor> PagePixels;
        UTexture2D* Page = LoadWadInterfacePicture(TEXT("UI/NOTES/") + File, PageSize, PagePixels)
            ? SaveInterfaceTexture(Import, TEXT("Journal"), File, PageSize, PagePixels) : nullptr;
        if (!Page) { Output.Logf(TEXT("Could not import finished source journal page %s."), *File); return false; }
        Data->JournalPageCatalog.Add(PageId, Page);
    }
    if (Data->JournalPageCatalog.IsEmpty()) { Output.Log(TEXT("No finished source journal pages were available.")); return false; }
    Output.Logf(TEXT("Imported %d finished original journal page bitmaps into the shared runtime catalog."), Data->JournalPageCatalog.Num());
    TArray<FString> Pictures = {
        TEXT("UI/3DUI/KEYBUT"), TEXT("UI/3DUI/ESCMLINE"),
        TEXT("UI/3DUI/MAINBACK"), TEXT("UI/3DUI/INVBAR3"), TEXT("UI/3DUI/STABAR"),
        TEXT("UI/3DUI/EQPBAR"), TEXT("UI/3DUI/2EQBUTN"), TEXT("UI/3DUI/2INVBUTN"),
        TEXT("UI/3DUI/JNLBAR"), TEXT("UI/3DUI/RWND"), TEXT("UI/3DUI/FFWD"),
        TEXT("UI/3DUI/NTSBAR"), TEXT("UI/3DUI/NOTESSB"), TEXT("UI/3DUI/2JOURNBT"), TEXT("UI/3DUI/2NOTESBT"),
        TEXT("UI/3DUI/OPTBAR"), TEXT("UI/3DUI/OPTSB"), TEXT("UI/3DUI/SLIDER"), TEXT("UI/3DUI/CNTRLBAR"),
        TEXT("UI/3DUI/CNTRLSB"), TEXT("UI/CREATEC/CRC_TOG1"), TEXT("UI/CREATEC/CRC_TOG2"),
        TEXT("UI/3DUI/VIEWBAR"), TEXT("UI/3DUI/VIEWSB"),
        TEXT("UI/3DUI/AMMBAR"), TEXT("UI/3DUI/AMMSELUP"), TEXT("UI/3DUI/AMMSELDN"), TEXT("UI/3DUI/AMMGET"),
        TEXT("UI/3DUI/MONBAR2"), TEXT("UI/3DUI/PGET1"), TEXT("UI/3DUI/PGET5"),
        TEXT("UI/3DUI/GGET1"), TEXT("UI/3DUI/GGET5"), TEXT("UI/3DUI/SGET1"),
        TEXT("UI/3DUI/SGET5"), TEXT("UI/3DUI/CGET1"), TEXT("UI/3DUI/CGET5"),
        TEXT("UI/COMMON/LTARROW"), TEXT("UI/COMMON/RTARROW"), TEXT("UI/COMMON/UPARROW"), TEXT("UI/COMMON/DNARROW"), TEXT("UI/COMMON/CLOSEWIN")
    };
    for (int32 Frame = 0; Frame < 8; ++Frame)
    {
        Pictures.Add(FString::Printf(TEXT("UI/3DUI/POTION%d"), Frame));
    }
    for (int32 Class = 0; Class < UE_ARRAY_COUNT(NativeWadRules::CharacterClasses); ++Class)
    {
        Pictures.Add(FString::Printf(TEXT("UI/3DUI/SMPORT%02d"), Class));
    }
    for (int32 Picture = 0; Picture < 18; ++Picture)
    {
        Pictures.Add(FString::Printf(TEXT("UI/3DUI/RUNBUT%02d"), Picture));
        Pictures.Add(FString::Printf(TEXT("UI/3DUI/RUDBUT%02d"), Picture));
    }
    Data->Pictures.Reset();
    FIntPoint Size;
    TArray<FColor> Pixels;
    for (const FString& Picture : Pictures)
    {
        if (!LoadWadInterfacePicture(Picture, Size, Pixels))
        {
            Output.Logf(TEXT("Could not read classic HUD art %s."), *Picture);
            return false;
        }
        const FString Name = FPaths::GetCleanFilename(Picture);
        if (Name == TEXT("STABAR") || Name == TEXT("EQPBAR") || Name == TEXT("MONBAR2"))
        {
            if (Size != FIntPoint(111, 152))
            {
                Output.Logf(TEXT("The classic HUD art %s has unexpected dimensions."), *Name);
                return false;
            }
            // The original forms replace the values printed on their artwork.
            struct FField { int32 X; int32 Y; int32 Width; };
            constexpr FField StatisticsFields[] = {
                {5, 16, 99}, {90, 26, 14}, {90, 36, 14}, {90, 46, 14}, {90, 56, 14},
                {90, 66, 14}, {90, 76, 14}, {90, 86, 14}, {31, 102, 73}, {31, 112, 73},
                {54, 128, 50}, {54, 138, 50}
            };
            constexpr FField EquipmentFields[] = {
                {32, 99, 17}, {32, 108, 17}, {32, 117, 17}, {32, 126, 17},
                {85, 99, 17}, {85, 108, 17}, {85, 117, 17}, {85, 126, 17},
            };
            constexpr FField FinanceFields[] = {
                {75, 31, 28}, {75, 43, 28}, {75, 55, 28}, {75, 67, 28},
                {51, 100, 52}, {51, 112, 52}, {51, 124, 52}, {51, 136, 52},
            };
            const TConstArrayView<FField> Fields = Name == TEXT("STABAR")
                ? MakeArrayView(StatisticsFields) : Name == TEXT("EQPBAR") ? MakeArrayView(EquipmentFields) : MakeArrayView(FinanceFields);
            for (const auto& Field : Fields)
            {
                for (int32 Row = Field.Y + 1; Row < Field.Y + 7; ++Row)
                {
                    FColor* Start = Pixels.GetData() + Row * Size.X + Field.X + 1;
                    const FColor Background = *Start;
                    for (int32 Column = 0; Column < Field.Width - 1; ++Column)
                    {
                        Start[Column] = Background;
                    }
                }
            }
        }
        UTexture2D* Texture = SaveInterfaceTexture(Import, Folder, Name, Size, Pixels);
        if (!Texture)
        {
            return false;
        }
        Data->Pictures.Add(FName(*Name), Texture);
    }
    if (!ImportWadEffectIconArt(*Data,Output) || !NativeWadSpellFeedback::ImportCatalogSamples(*Data,Output)
        || !NativeWadItemFeedback::ImportCatalog(*Data,Output)) { return false; }
    // Source object definitions give weights in tenths of a kilogram.
    const struct { int32 Type; int32 Weight; const TCHAR* Sprite; } Items[] = {
        {NativeWadRules::IronDagger, 5, TEXT("DAGGER/DAGGER.CPC")},
        {NativeWadRules::Berry, 1, TEXT("BERI/BERI.CPC")},
        {NativeWadRules::ChurchKey, 1, TEXT("KEY2/KEY2.CPC")},
        {NativeWadRules::FeatherfallPotion, 2, TEXT("POTION17/POTION17.CPC")},
        {NativeWadRules::JugurthaJournal, 1, TEXT("BOOK/BOOK.CPC")},
        {958, 1, TEXT("NECKLACE/NECKLACE.CPC")},
        {NativeWadRules::OrbOfDefense, 1, TEXT("ORB5/ORB5.CPC")},
        {NativeWadRules::OrbOfTheUndead, 1, TEXT("ORB6/ORB6.CPC")},
        {NativeWadRules::ElymasNotes, 1, TEXT("SCRL8/SCRL8.CPC")},
        {NativeWadRules::WandOfDisintegration, 5, TEXT("WAND18/WAND18.CPC")},
        {NativeWadRules::OrbOfDestruction, 1, TEXT("ORB7/ORB7.CPC")},
        {NativeWadRules::Key1, 1, TEXT("KEY1/KEY1.CPC")},
        {NativeWadRules::Key4, 1, TEXT("KEY4/KEY4.CPC")},
        {NativeWadRules::Key9, 1, TEXT("KEY9/KEY9.CPC")},
        {NativeWadRules::ElmoreKey3, 1, TEXT("KEY3/KEY3.CPC")},
        {NativeWadRules::ElmoreKey5, 1, TEXT("KEY5/KEY5.CPC")},
        {NativeWadRules::ElmoreKey6, 1, TEXT("KEY6/KEY6.CPC")},
        {NativeWadRules::ElmoreKey8, 1, TEXT("KEY8/KEY8.CPC")},
    };
    for (const auto& Item : Items)
    {
        if (!LoadWadSprite(Item.Sprite, Size, Pixels))
        {
            Output.Logf(TEXT("Could not read classic HUD item art %s."), Item.Sprite);
            return false;
        }
        UTexture2D* Texture = SaveInterfaceTexture(Import, Folder, FString::Printf(TEXT("Item%d"), Item.Type), Size, Pixels);
        if (!Texture)
        {
            return false;
        }
        if(!NativeWadArt::RecordPicture(*Texture,EWadArtEncoding::Sprite,EWadArtPalette::InterfaceGame,
            TEXT("OBJS/")+FString(Item.Sprite),Size,Pixels,true)){return false;}
        Data->Items.Add(Item.Type, Texture);
        Data->ItemWeights.Add(Item.Type, Item.Weight);
    }
    Import.QueueSave(*Data);
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    {
        if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension()))
        {
            return false;
        }
    }
    Output.Logf(TEXT("Saved classic WAD HUD with %d pictures, %d item icons and FontTiny."),
        Data->Pictures.Num(), Data->Items.Num());
    return true;
}

bool RefreshNativeWadCharacterFrontend(FOutputDevice& Output)
{
    FAAWadNativeImport Import;
    Import.AssetRoot=TEXT("/Game/Maps/WadTown_Assets");
    auto* Content=LoadObject<UNativeWadTownData>(nullptr,TEXT("/Game/Maps/WadTown_Assets/Town/TownData.TownData"));
    auto* Hud=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if (!Content || !Hud || !ImportCharacterFrontend(Import,*Content,Output)
        || !ImportWadEffectIconArt(*Hud,Output) || !NativeWadSpellFeedback::ImportCatalogSamples(*Hud,Output)) { return false; }
    Hud->CharacterTitles=Content->CharacterTitles;
    Import.QueueSave(*Hud);
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    { if (!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())) { return false; } }
    Output.Log(TEXT("Saved original character frontend and spell feedback catalogs."));
    return true;
}

bool SaveNativeWadTown(FOutputDevice& Output)
{
    const FString MapPackage = NativeWadTown::Package;
    const bool bNew = !FPackageName::DoesPackageExist(MapPackage);
    if (FindPackage(nullptr, *MapPackage))
    {
        Output.Logf(TEXT("Unload the town package before creating %s."), *MapPackage);
        return false;
    }
    UWorld* World = bNew
        ? UWorld::CreateWorld(EWorldType::Editor, false, FName(*FPackageName::GetShortName(MapPackage)), CreatePackage(*MapPackage))
        : LoadObject<UWorld>(nullptr, NativeWadTown::ObjectPath);
    if (!World)
    {
        return false;
    }
    World->SetFlags(RF_Public | RF_Standalone);
    World->GetWorldSettings()->DefaultGameMode = ANativeWadTownGameMode::StaticClass();
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    UNativeWadTownData* Data = ImportTownContent(Import, Output);
    const TActorIterator<ANativeWadTownContent> Existing(World);
    ANativeWadTownContent* Content = Existing ? *Existing : World->SpawnActor<ANativeWadTownContent>();
    bool bSaved = Data && Content && (!bNew || World->SpawnActor<APlayerStart>());
    if (bSaved)
    {
        Content->Data = Data;
        FAssetCompilingManager::Get().FinishAllCompilation();
        for (UObject* Asset : Import.AssetsToSave)
        {
            bSaved &= SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension());
        }
        bSaved = bSaved && SaveAsset(*World, *FPackageName::GetMapPackageExtension());
    }
    if (bSaved)
    {
        if (bNew)
        {
            FAssetRegistryModule::AssetCreated(World);
        }
        Output.Logf(TEXT("Saved native WAD town at %s."), *MapPackage);
    }
    if (bNew)
    {
        World->DestroyWorld(false);
    }
    return bSaved;
}

bool SaveNativeWadLevel(const FString& MapPackage, const FString& WadPath, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || FPackageName::DoesPackageExist(MapPackage) || FindPackage(nullptr, *MapPackage))
    {
        Output.Log(TEXT("Native WAD import needs a loaded map and a new /Game/ package path."));
        return false;
    }
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    if (!Import.LoadWallMeshes())
    {
        Output.Log(TEXT("Missing native wall mesh materials. Run scripts/create_wall_materials.py in Unreal first."));
        return false;
    }
    const FName Name(*FPackageName::GetShortName(MapPackage));
    UPackage* Package = CreatePackage(*MapPackage);
    UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, Name, Package);
    if (!World)
    {
        return false;
    }
    World->SetFlags(RF_Public | RF_Standalone);
    ANativeWadLevel* Actor = World->SpawnActor<ANativeWadLevel>();
    Actor->SetActorLabel(TEXT("Amulets & Armor Level"));
    bool bSaved = Import.Populate(*Actor, *Map, Output) && Import.InstallGameplay(*World, *Actor, *Map, WadPath, Output);
    if (bSaved)
    {
        APostProcessVolume* Volume = World->SpawnActor<APostProcessVolume>();
        ConfigureWadLumen(Volume->Settings);
        Volume->bUnbound = true;
        Volume->SetActorLabel(TEXT("Sector Lighting and Lumen"));
        FAssetCompilingManager::Get().FinishAllCompilation();
        for (UObject* Asset : Import.AssetsToSave)
        {
            bSaved &= SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension());
        }
        bSaved = bSaved && SaveAsset(*World, *FPackageName::GetMapPackageExtension());
    }
    if (bSaved)
    {
        FAssetRegistryModule::AssetCreated(World);
        Output.Logf(TEXT("Saved native WAD level %s with %d sectors and %d lines (%d assets)."),
            *MapPackage, Map->Sectors.Num(), Map->Lines.Num(), Import.AssetsToSave.Num());
    }
    World->DestroyWorld(false);
    return bSaved;
}

bool RefreshNativeWadMissingMaterials(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    {
        Output.Log(TEXT("Missing-material refresh requires a loaded source MAP and an existing native map package."));
        return false;
    }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    {
        Output.Logf(TEXT("No matching native editor level in %s."), *MapPackage);
        return false;
    }
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    int32 Changed = 0;
    if (!Import.RefreshMissingMaterials(*Level, *Map, Output, Changed)) { return false; }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    {
        if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; }
    }
    if (Changed != 0 && !SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Refreshed %d missing-texture component material bindings in %s; geometry and lighting shells were retained."),
        Changed, *MapPackage);
    return true;
}

bool RefreshNativeWadPickupMetadata(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("Pickup metadata refresh needs a loaded source MAP and an existing native map package.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Logf(TEXT("No matching original geometry/topology in %s."), *MapPackage); return false; }

    TMap<ANativeWadPickup*, int32> SceneryIds;
    for (TActorIterator<ANativeWadScenery> It(World); It; ++It)
    {
        if (ANativeWadPickup* Pickup = It->GetPickup(); Pickup && Map->Things.IsValidIndex(It->GetSourceThingId())
            && uint16(Map->Things[It->GetSourceThingId()].Type) == Pickup->GetItemType())
        { SceneryIds.Add(Pickup, It->GetSourceThingId()); }
    }
    TMap<ANativeWadPickup*, uint16> Updates;
    int32 Matched = 0, Unbound = 0;
    for (TActorIterator<ANativeWadPickup> It(World); It; ++It)
    {
        if (It->IsDropped()) { continue; }
        int32 Id = INDEX_NONE;
        bool bGenerator = false;
        for (const FName Tag : It->Tags)
        {
            const FString Text = Tag.ToString();
            if (Text.StartsWith(TEXT("WAD Generator "))) { bGenerator = true; }
            if (!Text.StartsWith(TEXT("WAD Item Thing "))) { continue; }
            const FString Digits = Text.Mid(15);
            if (Digits.IsEmpty() || !Digits.IsNumeric() || !LexTryParseString(Id, *Digits))
            { Output.Logf(TEXT("Invalid source pickup tag %s in %s."), *Text, *MapPackage); return false; }
        }
        if (bGenerator) { continue; } // Generated objects have no authored map Thing payload.
        if (const int32* SceneryId = SceneryIds.Find(*It))
        {
            if (Id != INDEX_NONE && Id != *SceneryId)
            { Output.Logf(TEXT("Pickup/scenery source identity conflict in %s."), *MapPackage); return false; }
            Id = *SceneryId;
        }
        if (Id == INDEX_NONE)
        {
            const FVector Local = It->GetActorLocation() - Level->GetActorLocation();
            for (int32 Candidate = 0; Candidate < Map->Things.Num(); ++Candidate)
            {
                const FWadThing& Thing = Map->Things[Candidate];
                if (uint16(Thing.Type) != It->GetItemType() || Thing.X != FMath::RoundToInt32(Local.X)
                    || Thing.Y != FMath::RoundToInt32(Local.Y)) { continue; }
                if (Id != INDEX_NONE)
                { Output.Logf(TEXT("Ambiguous legacy pickup placement %s in %s; supply a source Thing tag."), *It->GetName(), *MapPackage); return false; }
                Id = Candidate;
            }
        }
        if (Id == INDEX_NONE) { ++Unbound; continue; } // Scripted defeat drops and other non-map objects keep their own metadata.
        if (!Map->Things.IsValidIndex(Id) || uint16(Map->Things[Id].Type) != It->GetItemType())
        { Output.Logf(TEXT("Source Thing identity/type mismatch for pickup %s in %s."), *It->GetName(), *MapPackage); return false; }
        ++Matched;
        const uint16 Data = uint16(Map->Things[Id].Flags);
        if (!It->HasAccessoryData() || It->GetAccessoryData() != Data) { Updates.Add(*It, Data); }
    }
    // Every binding is validated before mutation. Only actor payload properties change: no mesh,
    // materials, attachments, transforms, movement components, or navigation rebuilds are touched.
    for (const auto& [Pickup, Data] : Updates) { Pickup->Modify(); Pickup->SetAccessoryData(Data); }
    if (!Updates.IsEmpty() && !SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Refreshed source auxiliary metadata on %d/%d authored pickups in %s; retained %d non-map actors and all geometry."),
        Updates.Num(), Matched, *MapPackage, Unbound);
    return true;
}

bool CreateNativeWadSourceLightingCandidate(const FString& SourcePackage,const FString& CandidatePackage,
    const FString& WadPath,FOutputDevice& Output)
{
    const FDoomWadMapData* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||!SourcePackage.StartsWith(TEXT("/Game/Maps/"))||!FPackageName::DoesPackageExist(SourcePackage)
        ||!CandidatePackage.StartsWith(TEXT("/Game/Maps/SourceLightingCandidates/"))
        ||!FPackageName::IsValidLongPackageName(CandidatePackage)||FPackageName::DoesPackageExist(CandidatePackage)
        ||FindPackage(nullptr,*CandidatePackage))
    {Output.Log(TEXT("Candidate needs an existing source map and a NEW /Game/Maps/SourceLightingCandidates/<Name> destination. No overwrites."));return false;}
    auto* Original=LoadObject<UWorld>(nullptr,*(SourcePackage+TEXT(".")+FPackageName::GetShortName(SourcePackage)));
    auto* Source=Original?FAAWadNativeImport::FindMatchingLevel(*Original,*Map):nullptr;
    if(!Source||Source->IsSourceLightFeedbackEnabled()||(Original->WorldType!=EWorldType::Editor&&Original->WorldType!=EWorldType::Inactive))
    {Output.Log(TEXT("Candidate source must be a matching saved legacy editor world."));return false;}
    FAAWadNativeImport Import;
    if(!Import.InstallSourceLightMetadata(*Original,*Source,*Map,WadPath,Output,true)){return false;}
    // UWorld::PostDuplicate fixes contained actor/component and map-build-data references.
    // Shared static meshes/materials are referenced, never regenerated or modified.
    auto* Package=CreatePackage(*CandidatePackage);
    auto* Copy=Cast<UWorld>(StaticDuplicateObject(Original,Package,FName(*FPackageName::GetShortName(CandidatePackage)),
        RF_AllFlags,nullptr,EDuplicateMode::World));
    if(!Copy){Output.Log(TEXT("World duplication returned no candidate."));return false;}
    // Static duplication fixes references but does not populate UWorld's
    // transient Levels/owning-world state used by actor iterators.
    if(!Copy->IsInitialized())
    {
        Copy->WorldType=EWorldType::Inactive;
        Copy->InitWorld(UWorld::InitializationValues().AllowAudioPlayback(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false));
    }
    // ComponentToWorld is transient. Rebuild copied transform caches before
    // sampling light-owner XY; no construction scripts or physics are run.
    for(AActor* CopiedActor:Copy->PersistentLevel->Actors)
    {
        if(!CopiedActor){continue;}
        TInlineComponentArray<USceneComponent*> Components;CopiedActor->GetComponents(Components);
        for(auto* Component:Components){Component->UpdateComponentToWorld();}
    }
    auto* Level=Copy?FAAWadNativeImport::FindMatchingLevel(*Copy,*Map):nullptr;
    if(!Level){Output.Log(TEXT("Initialized candidate does not contain one matching native level."));return false;}
    if(!Import.InstallSourceLightMetadata(*Copy,*Level,*Map,WadPath,Output)){return false;}
    for(const auto& Owner:Level->GetSourceLightingMetadata().Illuminators)
    {if(Owner.BoundActor&&Owner.BoundActor->GetWorld()!=Copy){Output.Log(TEXT("Candidate retained a source-world light owner; refusing save."));return false;}}
    TArray<uint8> Bytes;FString Error;
    if(!FFileHelper::LoadFileToArray(Bytes,*WadPath)||!Level->SetSourceLightFeedbackEnabled(true,Bytes,Error))
    {Output.Logf(TEXT("Candidate opt-in preflight failed: %s"),*Error);return false;}
    Copy->SetFlags(RF_Public|RF_Standalone);FAssetRegistryModule::AssetCreated(Copy);
    if(!SaveAsset(*Copy,*FPackageName::GetMapPackageExtension())){return false;}
    Output.Logf(TEXT("Saved opt-in fixed70Hz source-light candidate %s; original %s was not modified or saved. No sprite graphs/geometry/art rebuilt."),*CandidatePackage,*SourcePackage);
    return true;
}

bool RefreshNativeWadSourceLighting(const FString& MapPackage,const FString& WadPath,FOutputDevice& Output,bool bPreflightOnly)
{
    const FDoomWadMapData* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||!MapPackage.StartsWith(TEXT("/Game/"))||!FPackageName::IsValidLongPackageName(MapPackage)
        ||!FPackageName::DoesPackageExist(MapPackage))
    {Output.Log(TEXT("Source lighting metadata refresh needs the original loaded MAP and an existing native package."));return false;}
    UWorld* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive))
    {Output.Log(TEXT("No matching saved native editor topology for source lighting metadata."));return false;}
    FAAWadNativeImport Import;
    if(!Import.InstallSourceLightMetadata(*World,*Level,*Map,WadPath,Output,bPreflightOnly)){return false;}
    if(bPreflightOnly){return true;}
    if(!SaveAsset(*World,*FPackageName::GetMapPackageExtension())){return false;}
    Output.Logf(TEXT("Saved only source-light metadata in %s. Existing lighting model/mode, geometry, materials, transforms, collision, actor identities and pickups were retained."),*MapPackage);
    return true;
}

bool RefreshNativeWadOrdinaryScenery(const FString& MapPackage, const FString& SourceWadPath, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("Ordinary scenery refresh needs its loaded original MAP and an existing native map.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Log(TEXT("No matching saved native editor topology for ordinary scenery refresh.")); return false; }
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    if (!Import.InstallOrdinaryScenery(*World, *Level, *Map, Output, SourceWadPath)) { return false; }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    { if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Ordinary scenery-only refresh saved %s; all existing identities, edited actor transforms/materials and attached pickups retained. No level geometry or encounters rebuilt."), *MapPackage);
    return true;
}

bool RefreshNativeWadL151Encounters(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || FPackageName::GetShortName(MapPackage) != TEXT("L151")
        || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage) || !Map->Things.IsValidIndex(31) || Map->Things[31].Type != 3002)
    { Output.Log(TEXT("L151 encounter refresh needs its loaded original MAP and saved native L151 package.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Log(TEXT("No matching native editor topology for L151 encounter refresh.")); return false; }
    FAAWadNativeImport::InitializeEncounterTopology(*Level);
    TMap<FName, ANativeWadGuardian*> Existing;
    int32 Expected = 0;
    for (int32 Id = 0; Id < Map->Things.Num(); ++Id)
    {
        const FWadThing& Thing = Map->Things[Id];
        if (Thing.Type != 3001 && Thing.Type != 3002) { continue; }
        ++Expected;
        const FName Tag(*(Id == 31 ? FString(TEXT("L151 Gaiseric Magician")) : FString::Printf(TEXT("WAD Creature Thing %d"), Id)));
        if (Level->FindWadSector(FVector2D(Thing.X, Thing.Y)) == INDEX_NONE)
        { Output.Logf(TEXT("L151 source creature Thing%d is outside native footprints."), Id); return false; }
        for (TActorIterator<ANativeWadGuardian> Enemy(World); Enemy; ++Enemy)
        {
            if (!Enemy->ActorHasTag(Tag)) { continue; }
            if (Existing.Contains(Tag) || (Enemy->GetLookSourceType() != 0 && Enemy->GetLookSourceType() != Thing.Type))
            { Output.Logf(TEXT("Conflicting existing L151 creature identity %s."), *Tag.ToString()); return false; }
            Existing.Add(Tag, *Enemy);
        }
    }
    ANativeWadGuardian* Slice = Existing.FindRef(TEXT("L151 Gaiseric Magician"));
    if (!Slice || Slice->Tags.IsEmpty() || Slice->Tags[0] != FName(TEXT("L151 Gaiseric Magician")))
    { Output.Log(TEXT("The original L151 slice actor/primary checkpoint tag must be present before the bounded refresh.")); return false; }
    for (TActorIterator<ANativeWadGuardian> Enemy(World); Enemy; ++Enemy)
    {
        if (Enemy->ActorHasTag(TEXT("WAD Creature Thing 31")))
        { Output.Log(TEXT("A duplicate generic L151 Thing31 exists; refusing an ambiguous identity migration.")); return false; }
    }
    const FString SlicePath = Slice->GetPathName();
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    if (!Import.InstallRetreatEncounters(*World, *Level, *Map, Output, 0, true)) { return false; }
    int32 Actual = 0;
    for (TActorIterator<ANativeWadGuardian> Enemy(World); Enemy; ++Enemy)
    {
        if (Enemy->GetSourceType() == 3001 || Enemy->GetSourceType() == 3002) { ++Actual; }
    }
    if (Actual != Expected || Slice->GetPathName() != SlicePath || !Slice->ActorHasTag(TEXT("L151 Gaiseric Magician")))
    { Output.Log(TEXT("L151 refresh did not preserve exact source counts and the old slice actor identity.")); return false; }
    for (const auto& [Tag, Enemy] : Existing)
    {
        if (!IsValid(Enemy) || !Enemy->ActorHasTag(Tag))
        { Output.Log(TEXT("L151 refresh replaced an existing tagged creature.")); return false; }
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    { if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Refreshed %d exact L151 barbarian placements; retained %d existing actor identities including %s. Geometry, scripts, pickups, generators and scenery were not rebuilt."),
        Actual, Existing.Num(), *SlicePath);
    return true;
}

bool SaveNativeWadNightVision(FOutputDevice& Output)
{
    FAAWadNativeImport Import;
    Import.AssetRoot = TEXT("/Game/WadInterface");
    auto* Catalog = LoadObject<UNativeWadHudData>(nullptr, UNativeWadHudData::ObjectPath);
    auto* Material = Import.FindOrCreateAsset<UMaterial>(TEXT("Effects"), TEXT("M_WadNightVision"));
    auto* Swatch = Import.FindOrCreateAsset<UMaterial>(TEXT("Effects"), TEXT("M_WadNightVisionSwatch"));
    if (!Catalog || !Material || !Swatch) { return false; }
    Material->MaterialDomain = MD_PostProcess;
    Material->BlendableLocation = BL_SceneColorAfterTonemapping;
    Material->BlendablePriority = 0;
    Material->bIsBlendable = true;
    auto& Expressions = Material->GetExpressionCollection();
    Expressions.Empty();
    const auto Texture = [&](ESceneTextureId Id)
    {
        auto* Node = NewObject<UMaterialExpressionSceneTexture>(Material);
        Node->SceneTextureId = Id;
        Node->bFiltered = false;
        Expressions.AddExpression(Node);
        return Node;
    };
    auto* Scene = Texture(PPI_PostProcessInput0);
    auto* Depth = Texture(PPI_SceneDepth);
    auto* SkyDepth = Texture(PPI_CustomDepth);
    auto* Stencil = Texture(PPI_CustomStencil);
    auto* Power = NewObject<UMaterialExpressionScalarParameter>(Material);
    Power->ParameterName = NativeWadNightVision::PowerParameter;
    Power->DefaultValue = 0.0f;
    Expressions.AddExpression(Power);
    auto* SpriteMode=NewObject<UMaterialExpressionScalarParameter>(Material);
    SpriteMode->ParameterName=NativeWadNightVision::SourceSpriteModeParameter;
    SpriteMode->DefaultValue=0.0f;Expressions.AddExpression(SpriteMode);
    auto* Lift = NewObject<UMaterialExpressionCustom>(Material);
    Lift->Description = TEXT("Per-view source sprite shade plus SeeDark adjustment; neutral legacy NightVision; visible sky exclusion");
    Lift->OutputType = CMOT_Float3;
    Lift->Inputs.SetNum(6);
    const FName Names[] = {TEXT("InputColor"), TEXT("OpaqueDepth"), TEXT("SkyDepth"), TEXT("SkyStencil"), TEXT("VisionPower"),TEXT("SourceSpriteMode")};
    UMaterialExpression* Nodes[] = {Scene, Depth, SkyDepth, Stencil, Power, SpriteMode};
    for (int32 Index = 0; Index < 6; ++Index)
    { Lift->Inputs[Index].InputName = Names[Index]; Lift->Inputs[Index].Input.Connect(0, Nodes[Index]); }
    Lift->Code = TEXT("float3 Color = InputColor.rgb;\n")
        TEXT("float Tolerance = max(1.0, SkyDepth.r * 0.0001);\n")
        TEXT("bool VisibleSky = abs(SkyStencil.r - 254.0) < 0.5 && SkyDepth.r > 0.0 && OpaqueDepth.r > 0.0 && OpaqueDepth.r >= SkyDepth.r - Tolerance;\n")
        TEXT("float SpriteTolerance = max(0.02, abs(OpaqueDepth.r) * 0.0000001);\n")
        TEXT("bool VisibleSourceSprite = SourceSpriteMode > 0.5 && SkyStencil.r >= 31.5 && SkyStencil.r < 95.5 && SkyDepth.r > 0.0 && OpaqueDepth.r > 0.0 && abs(SkyDepth.r - OpaqueDepth.r) <= SpriteTolerance;\n")
        TEXT("if (VisibleSourceSprite) { float SourceShade = clamp(round(SkyStencil.r) - 32.0 + floor(clamp(VisionPower, 0.0, 127.0) * 0.5), 0.0, 63.0); return Color * (SourceShade / 63.0); }\n")
        TEXT("if (VisibleSky || VisionPower <= 0.0) return Color;\n")
        TEXT("float Luminance = saturate(dot(Color, float3(0.2126, 0.7152, 0.0722)));\n")
        TEXT("float Shadow = 1.0 - Luminance;\n")
        TEXT("float Gain = 1.0 + 2.0 * clamp(VisionPower, 0.0, 127.0) / 127.0 * Shadow * Shadow;\n")
        TEXT("return saturate(Color * Gain);\n");
    Expressions.AddExpression(Lift);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Lift);
    Material->PostEditChange();
    Swatch->SetShadingModel(MSM_Unlit);
    Swatch->TwoSided = true;
    auto& SwatchExpressions = Swatch->GetExpressionCollection();
    SwatchExpressions.Empty();
    auto* Color = NewObject<UMaterialExpressionVectorParameter>(Swatch);
    Color->ParameterName = TEXT("SwatchColor");
    Color->DefaultValue = FLinearColor::White;
    SwatchExpressions.AddExpression(Color);
    Swatch->GetEditorOnlyData()->EmissiveColor.Connect(0, Color);
    Swatch->PostEditChange();
    FAssetCompilingManager::Get().FinishAllCompilation();
    const bool VisionReady=NativeWadShaderReadiness::Prepare(*Material);
    const bool SwatchReady=NativeWadShaderReadiness::Prepare(*Swatch);
    if (!VisionReady||!SwatchReady)
    { Output.Log(TEXT("NightVision import needs complete actual rendered shader maps for both owned materials; no success claim or catalog update.")); return false; }
    const FMaterialResource* Resource = Material->GetMaterialResource(GMaxRHIFeatureLevel);
    if (!Resource || !Resource->GetCompileErrors().IsEmpty())
    { Output.Log(TEXT("NightVision postprocess material did not compile; no success claim or catalog update.")); return false; }
    const FMaterialResource* SwatchResource = Swatch->GetMaterialResource(GMaxRHIFeatureLevel);
    FLinearColor SwatchDefault;float VisionDefault=-1;
    if (!SwatchResource || !SwatchResource->GetCompileErrors().IsEmpty()
        || !Swatch->GetVectorParameterValue(FMaterialParameterInfo(TEXT("SwatchColor")),SwatchDefault)
        || !SwatchDefault.Equals(FLinearColor::White,UE_SMALL_NUMBER)
        || !Material->GetScalarParameterValue(FMaterialParameterInfo(NativeWadNightVision::PowerParameter),VisionDefault)
        || VisionDefault!=0)
    { Output.Log(TEXT("NightVision saved graph/swatch compilation/parameter defaults are invalid; no catalog update.")); return false; }

    Catalog->Modify();
    Catalog->NightVisionPostProcess = Material; // Hard catalog reference keeps the shared parent in cooked content.
    for (UObject* Asset : {static_cast<UObject*>(Material), static_cast<UObject*>(Swatch), static_cast<UObject*>(Catalog)})
    { if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; } }
    Output.Log(TEXT("Saved per-camera NightVision postprocess parent and controlled review swatch material. Source palette-shade parity remains open; r.CustomDepth=3 and visible-sky classification are required."));
    return SaveNativeWadItemRules(Output);
}

bool RefreshNativeWadTerrainFriction(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("Terrain friction refresh needs a loaded source MAP and existing native map.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Logf(TEXT("No matching native editor topology in %s."), *MapPackage); return false; }
    FAAWadNativeImport Import;
    if (!Import.InstallTerrainFriction(*Level, *Map, Output)) { return false; }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Refreshed source friction metadata on %d sectors in %s; all geometry/components/materials retained."),
        Map->Sectors.Num(), *MapPackage);
    return true;
}

bool RefreshNativeWadSkeletonKnights(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || !MapPackage.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage)
        || !Map->Things.ContainsByPredicate([](const FWadThing& Thing) { return Thing.Type == 1033; }))
    { Output.Log(TEXT("Skeleton Knight refresh needs a loaded source MAP containing1033 and an existing native map.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Logf(TEXT("No matching native editor topology in %s."), *MapPackage); return false; }
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    if (!Import.InstallRetreatEncounters(*World, *Level, *Map, Output, 1033)) { return false; }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    { if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Refreshed only source1033 Skeleton Knight actors/art in %s; retained tagged identities, transforms and all native geometry."), *MapPackage);
    return true;
}

bool RefreshNativeWadAcidEnvironment(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || FPackageName::GetShortName(MapPackage) != TEXT("L75") || !MapPackage.StartsWith(TEXT("/Game/"))
        || !FPackageName::IsValidLongPackageName(MapPackage) || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("Acid environment refresh needs the loaded original L75 MAP and existing /Game/Maps/L75 package.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Log(TEXT("Acid environment refresh found no matching native editor topology.")); return false; }
    FAAWadNativeImport Import;
    if (!Import.InstallL75AcidEnvironment(*Level, *Map, Output)) { return false; }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    return true;
}

bool RefreshNativeWadAmbientAudio(const FString& MapPackage,const FString& WadPath,FOutputDevice& Output)
{
    const auto* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||!MapPackage.StartsWith(TEXT("/Game/"))||!FPackageName::IsValidLongPackageName(MapPackage)||!FPackageName::DoesPackageExist(MapPackage)){return false;}
    UWorld* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
    if(!FAAWadNativeImport::InstallAmbientEmitters(*Level,*Map,WadPath,Output)){return false;}
    return SaveAsset(*World,*FPackageName::GetMapPackageExtension());
}

bool RefreshNativeWadColorFlash(FOutputDevice& Output)
{
    const FString File=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/L41.MAP");
    if (!UDoomWadLoader::LoadDoomWadMap(File,TEXT("L41"))) { return false; }
    const auto* Map=UDoomWadLoader::GetLastWadMapData();
    auto* World=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L41.L41"));
    auto* Level=World&&Map?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if (!Level || (World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)) { return false; }
    FAAWadNativeImport Import;
    if (!Import.RefreshL41ColorFlash(*Level,*Map,Output) || !SaveAsset(*World,*FPackageName::GetMapPackageExtension())) { return false; }
    Output.Log(TEXT("Saved bounded L41 activity211 source ColorFlash metadata; retained commands unchanged."));
    return true;
}

bool RefreshNativeWadL41ScriptMissiles(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    if (!Map || FPackageName::GetShortName(MapPackage) != TEXT("L41") || !MapPackage.StartsWith(TEXT("/Game/"))
        || !FPackageName::IsValidLongPackageName(MapPackage) || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("L41 missile refresh needs the loaded original MAP and existing native L41 package.")); return false; }
    UWorld* World = LoadObject<UWorld>(nullptr, *(MapPackage + TEXT(".") + FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level = World ? FAAWadNativeImport::FindMatchingLevel(*World, *Map) : nullptr;
    if (!Level || (World->WorldType != EWorldType::Editor && World->WorldType != EWorldType::Inactive))
    { Output.Log(TEXT("L41 missile refresh requires a saved native editor topology; running gameplay is not mutated.")); return false; }
    FAAWadNativeImport Import;
    Import.AssetRoot = MapPackage + TEXT("_Assets");
    if (!Import.RefreshL41ScriptMissiles(*Level, *Map, Output)) { return false; }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Import.AssetsToSave)
    { if (!SaveAsset(*Asset, *FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World, *FPackageName::GetMapPackageExtension())) { return false; }
    return true;
}

bool RefreshNativeWadPackedDruids(const FString& MapPackage, FOutputDevice& Output)
{
    const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
    const FString Name=FPackageName::GetShortName(MapPackage);
    if (!Map || (Name!=TEXT("L31") && Name!=TEXT("L22")) || !MapPackage.StartsWith(TEXT("/Game/"))
        || !FPackageName::IsValidLongPackageName(MapPackage) || !FPackageName::DoesPackageExist(MapPackage))
    { Output.Log(TEXT("Packed Druid refresh needs original L31/L22 MAP and its existing native package.")); return false; }
    const int32 PoisonCount=Map->Things.FilterByPredicate([](const auto& T){return uint16(T.Type)==33787;}).Num();
    const int32 BossCount=Map->Things.FilterByPredicate([](const auto& T){return uint16(T.Type)==46075;}).Num();
    if (PoisonCount!=(Name==TEXT("L31")?5:8) || BossCount!=(Name==TEXT("L31")?0:1))
    { Output.Log(TEXT("Original packed Druid placements do not match the audited map.")); return false; }
    UWorld* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+Name));
    auto* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if (!Level || (World->WorldType!=EWorldType::Editor && World->WorldType!=EWorldType::Inactive))
    { Output.Log(TEXT("Packed Druid refresh requires a saved native editor topology.")); return false; }
    FAAWadNativeImport Import; Import.AssetRoot=MapPackage+TEXT("_Assets");
    // Generator tables, script triggers, journal pickup, geometry and unrelated actors are not reinstalled.
    const FString WadPath=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe")/(Name+TEXT(".MAP"));
    if (!Import.InstallCampaignCreatures(*World,*Level,*Map,WadPath,Output,true)) { return false; }
    int32 ActualPoison=0,ActualBoss=0;
    for (TActorIterator<ANativeWadGuardian> Enemy(World);Enemy;++Enemy)
    { ActualPoison+=Enemy->GetSourceType()==33787; ActualBoss+=Enemy->GetSourceType()==46075; }
    if (ActualPoison!=PoisonCount || ActualBoss!=BossCount)
    { Output.Log(TEXT("Packed Druid refresh would leave duplicate or missing source identities.")); return false; }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset:Import.AssetsToSave)
    { if (!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World,*FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Restored %d Ulfilas Druids and%d Jugurtha with full source IDs/palettes in%s; retained geometry, scripts, journal and existing checkpoint tags."),ActualPoison,ActualBoss,*Name);
    return true;
}

namespace
{
    const TSet<int32> ShieldFrameTypes{712,4808,8904,13000,21192,25288,29384,33480,37576,41672,45768};
    constexpr const TCHAR* ShieldRoot=TEXT("/Game/WadInterface/Inventory");
    FString ShieldObject(const TCHAR* Prefix,bool bLegacy)
    {
        const FString Name=FString(Prefix)+TEXT("_SHIELD02_PLH0")+(bLegacy?TEXT("2"):TEXT("1"));
        return FString(ShieldRoot)/TEXT("Things")/Name+TEXT(".")+Name;
    }
    bool ShieldPixels(bool Legacy,FIntPoint& Size,TArray<FColor>& Pixels,EWadArtPalette Domain=EWadArtPalette::InterfaceGame)
    { return LoadWadSprite(Legacy?TEXT("SHIELD02/PLH02.CPC"):TEXT("SHIELD02/PLH01.CPC"),Size,Pixels,{},Domain); }
    bool MatchShieldDomain(UTexture2D& Texture,bool Legacy,EWadArtPalette Domain);
    bool SourceShieldMaterial(UMaterialInterface* Interface,UTexture2D* Texture,bool AllowWorld=false)
    {
        auto* Material=Cast<UMaterial>(Interface);if (!Material || !Texture || Material->MaterialDomain!=MD_Surface || Material->BlendMode!=BLEND_Masked
            || !Material->TwoSided || !Material->GetShadingModels().HasOnlyShadingModel(MSM_Unlit)
            || Material->bUseMaterialAttributes || Material->bDisableDepthTest
            || Material->OpacityMaskClipValue!=GetDefault<UMaterial>()->OpacityMaskClipValue) { return false; }
        const auto& Expressions=Material->GetExpressionCollection().Expressions;
        if (Expressions.Num()!=2) { return false; }
        UMaterialExpressionTextureSample* Sample=nullptr;UMaterialExpressionMultiply* Multiply=nullptr;
        for (UMaterialExpression* Expression:Expressions)
        { if (auto* S=Cast<UMaterialExpressionTextureSample>(Expression)) { Sample=S; }if (auto* M=Cast<UMaterialExpressionMultiply>(Expression)) { Multiply=M; } }
        if (!Sample || !Multiply) { return false; }
        bool ExactSample=Sample->Texture==Texture;
        if(!ExactSample&&AllowWorld)
        {
            auto* World=Cast<UTexture2D>(Sample->Texture);
            const auto* Provenance=World?NativeWadArt::GetSource(*World):nullptr;
            ExactSample=World&&World->GetPathName()==TEXT("/Game/WadWorldArt/Items/T_SHIELD02_PLH01.T_SHIELD02_PLH01")
                &&Provenance&&Provenance->Palette==EWadArtPalette::WorldStandard
                &&MatchShieldDomain(*World,false,EWadArtPalette::WorldStandard);
        }
        if (!ExactSample || Multiply->A.Expression!=Sample || Multiply->A.OutputIndex!=0
            || Multiply->B.Expression || Multiply->ConstB!=0.35f || Sample->Coordinates.Expression || Sample->ConstCoordinate!=0
            || Sample->SamplerType!=SAMPLERTYPE_Color || Sample->SamplerSource!=SSM_FromTextureAsset) { return false; }
        for (int32 Property=0;Property<MP_MAX;++Property)
        {
            auto* Input=Material->GetExpressionInputForProperty(EMaterialProperty(Property));if (!Input) { continue; }
            if (Property==MP_EmissiveColor) { if (Input->Expression!=Multiply || Input->OutputIndex!=0) { return false; } }
            else if (Property==MP_OpacityMask) { if (Input->Expression!=Sample || Input->OutputIndex!=4) { return false; } }
            else if (Input->Expression) { return false; }
        }
        return true;
    }
    FString ShieldNonArtState(UNativeWadHudData& Catalog)
    {
        FString Text;
        auto Details=Catalog.ItemDetails;
        for (auto& [Type,D]:Details) { if (ShieldFrameTypes.Contains(Type)) { D.WorldMaterial.Reset(); } }
        auto Icons=Catalog.Items;for (int32 Type:ShieldFrameTypes) { Icons.Remove(Type); }
        for (TFieldIterator<FProperty> P(Catalog.GetClass());P;++P)
        {
            if (P->HasAnyPropertyFlags(CPF_Transient)) { continue; }
            Text+=P->GetName()+TEXT("=");
            const void* Value=P->GetName()==TEXT("ItemDetails")?static_cast<const void*>(&Details)
                :P->GetName()==TEXT("Items")?static_cast<const void*>(&Icons):P->ContainerPtrToValuePtr<void>(&Catalog);
            P->ExportTextItem_Direct(Text,Value,nullptr,&Catalog,PPF_None);Text+=TEXT("\n");
        }
        FTCHARToUTF8 Utf8(*Text);return NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length()));
    }
    TArray<TSharedPtr<FJsonValue>> ShieldCatalogReport(UNativeWadHudData& Catalog)
    {
        TArray<TSharedPtr<FJsonValue>> Out;TArray<int32> Types=ShieldFrameTypes.Array();Types.Sort();
        for (int32 Type:Types)
        {
            auto E=MakeShared<FJsonObject>();E->SetNumberField(TEXT("type"),Type);
            auto* Icon=Catalog.Items.FindRef(Type).Get();E->SetStringField(TEXT("icon"),GetPathNameSafe(Icon));
            if (Icon) { TArray64<uint8> Bytes;if (Icon->Source.GetMipData(Bytes,0)) { E->SetStringField(TEXT("pixels"),NativeWadArt::SHA1(MakeArrayView(Bytes.GetData(),int32(Bytes.Num())))); } }
            if (const auto* D=Catalog.ItemDetails.Find(Type))
            { E->SetStringField(TEXT("world"),D->WorldMaterial.ToSoftObjectPath().ToString());E->SetNumberField(TEXT("width"),D->SpriteSize.X);E->SetNumberField(TEXT("height"),D->SpriteSize.Y); }
            Out.Add(MakeShared<FJsonValueObject>(E));
        }
        return Out;
    }
}

namespace
{
bool MatchShieldDomain(UTexture2D& Texture,bool Legacy,EWadArtPalette Domain)
{
    FIntPoint Size;TArray<FColor> Expected;TArray64<uint8> Actual;
    if (!ShieldPixels(Legacy,Size,Expected,Domain) || Texture.Source.GetSizeX()!=Size.X || Texture.Source.GetSizeY()!=Size.Y
        || Texture.Source.GetFormat()!=TSF_BGRA8 || Texture.Source.GetNumMips()!=1 || !Texture.Source.GetMipData(Actual,0)
        || Texture.Filter!=TF_Nearest || !Texture.SRGB || !Texture.NeverStream || Texture.CompressionSettings!=TC_EditorIcon
        || Texture.MipGenSettings!=TMGS_NoMipmaps || Texture.AddressX!=TA_Clamp || Texture.AddressY!=TA_Clamp
        || Actual.Num()!=int64(Expected.Num())*sizeof(FColor)
        || FMemory::Memcmp(Actual.GetData(),Expected.GetData(),Actual.Num())) { return false; }
    if (const auto* P=NativeWadArt::GetSource(Texture))
    {
        TArray<uint8> Raw;
        const FString File=Legacy?TEXT("OBJS/SHIELD02/PLH02.CPC"):TEXT("OBJS/SHIELD02/PLH01.CPC");
        if (!P->IsValid() || P->ResourcePath!=File || P->Encoding!=EWadArtEncoding::Sprite || P->Palette!=Domain
            || !P->ColorTable.IsEmpty() || !P->bZeroTransparent || P->bAuthoredMips || P->OriginalSize!=Size
            || !FFileHelper::LoadFileToArray(Raw,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal")/File))
            || P->SourceSHA1!=NativeWadArt::SHA1(Raw) || P->MipSHA1.Num()!=1
            || P->MipSHA1[0]!=NativeWadArt::SHA1(MakeArrayView(Actual.GetData(),int32(Actual.Num())))) { return false; }
    }
    return true;
}
}
bool MatchesNativeWadShieldFrameTexture(UTexture2D& Texture,bool Legacy)
{return MatchShieldDomain(Texture,Legacy,EWadArtPalette::InterfaceGame);}

int32 RebindNativeWadShieldFrameMaterials(UWorld& World,UMaterialInterface& Old,UMaterialInterface& New)
{ return FAAWadNativeImport::RebindShieldFrame(World,Old,New); }

bool RefreshNativeWadShieldInitialFrame(const FString& MapPackage,bool Apply,FOutputDevice& Output)
{
    if (!MapPackage.StartsWith(TEXT("/Game/Maps/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage)) { return false; }
    auto* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    if (!World || (World->WorldType!=EWorldType::Editor && World->WorldType!=EWorldType::Inactive)) { return false; }
    int32 NativeLevels=0;for (TActorIterator<ANativeWadLevel> Level(World);Level;++Level) { ++NativeLevels; }
    if (NativeLevels!=1) { Output.Log(TEXT("Shield art refresh needs exactly one saved native WAD level."));return false; }
    auto* Catalog=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);if (!Catalog) { return false; }
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("applied"),Apply);
    Report->SetStringField(TEXT("map"),MapPackage);Report->SetStringField(TEXT("nonart_before"),ShieldNonArtState(*Catalog));
    Report->SetArrayField(TEXT("catalog_before"),ShieldCatalogReport(*Catalog));
    auto* OldTexture=LoadObject<UTexture2D>(nullptr,*ShieldObject(TEXT("T"),true));
    auto* OldMaterial=LoadObject<UMaterialInterface>(nullptr,*ShieldObject(TEXT("M"),true));
    const bool OldPixels=OldTexture && OldTexture->GetPathName()==ShieldObject(TEXT("T"),true) && MatchesNativeWadShieldFrameTexture(*OldTexture,true);
    const bool OldGraph=OldPixels && OldMaterial && OldMaterial->GetPathName()==ShieldObject(TEXT("M"),true) && SourceShieldMaterial(OldMaterial,OldTexture);
    const FString NewTexturePath=ShieldObject(TEXT("T"),false),NewMaterialPath=ShieldObject(TEXT("M"),false);
    auto* NewTexture=FindObject<UTexture2D>(nullptr,*NewTexturePath);
    auto* NewMaterial=FindObject<UMaterialInterface>(nullptr,*NewMaterialPath);
    if (!NewTexture && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(NewTexturePath))) { NewTexture=LoadObject<UTexture2D>(nullptr,*NewTexturePath); }
    if (!NewMaterial && FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(NewMaterialPath))) { NewMaterial=LoadObject<UMaterialInterface>(nullptr,*NewMaterialPath); }
    const bool NewExists=NewTexture || NewMaterial;
    if (NewExists && (!NewTexture || !NewMaterial || NewTexture->GetPathName()!=NewTexturePath || NewMaterial->GetPathName()!=NewMaterialPath
        || !MatchesNativeWadShieldFrameTexture(*NewTexture,false)
        || !SourceShieldMaterial(NewMaterial,NewTexture,true)))
    { Output.Log(TEXT("Preserved an existing PLH01 override/partial asset pair; shield migration needs review."));return false; }
    FAAWadNativeImport Import;Import.AssetRoot=ShieldRoot;
    if (!NewExists && Apply && OldPixels)
    {
        // InterfaceIcon explicitly creates/retains the approved GAME expansion;
        // SpriteMaterial may independently create its WorldStandard sample.
        NewTexture=Import.InterfaceIcon(TEXT("SHIELD02_PLH01"),TEXT("SHIELD02/PLH01.CPC"));
        NewMaterial=Import.SpriteMaterial(TEXT("SHIELD02_PLH01"),TEXT("SHIELD02/PLH01.CPC"));
        if (!NewMaterial || !NewTexture) { return false; }
    }
    if (NewTexture && Apply && !NativeWadArt::GetSource(*NewTexture))
    {
        FIntPoint Size;TArray<FColor> Pixels;TArray<uint8> Raw;
        if (!ShieldPixels(false,Size,Pixels) || !FFileHelper::LoadFileToArray(Raw,*(FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS/SHIELD02/PLH01.CPC")))) { return false; }
        FWadArtProvenance P;P.Encoding=EWadArtEncoding::Sprite;P.Palette=EWadArtPalette::InterfaceGame;P.ResourcePath=TEXT("OBJS/SHIELD02/PLH01.CPC");
        P.OriginalSize=Size;P.bZeroTransparent=true;P.SourceSHA1=NativeWadArt::SHA1(Raw);
        P.MipSHA1.Add(NativeWadArt::SHA1(MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*int32(sizeof(FColor)))));
        NewTexture->Modify();if (!NativeWadArt::RecordSource(*NewTexture,P)) { return false; }Import.QueueSave(*NewTexture);
    }
    int32 Icons=0,Worlds=0,Bindings=0,Preserved=0;
    for (int32 Type:ShieldFrameTypes)
    {
        const bool GeneratedIcon=Catalog->Items.FindRef(Type)==OldTexture && OldTexture && OldPixels;
        auto* Details=Catalog->ItemDetails.Find(Type);
        const bool GeneratedWorld=Details && Details->WorldMaterial.ToSoftObjectPath().ToString()==ShieldObject(TEXT("M"),true) && OldGraph;
        if (GeneratedIcon) { ++Icons;if (Apply && NewTexture) { Catalog->Modify();Catalog->Items.Add(Type,NewTexture); } }
        else if (Catalog->Items.Contains(Type) && Catalog->Items.FindRef(Type)!=NewTexture) { ++Preserved; }
        if (GeneratedWorld) { ++Worlds;if (Apply && NewMaterial) { Catalog->Modify();Details->WorldMaterial=NewMaterial; } }
        else if (Details && !Details->WorldMaterial.IsNull() && Details->WorldMaterial.ToSoftObjectPath().ToString()!=ShieldObject(TEXT("M"),false)) { ++Preserved; }
        // Both real shield pictures are64x64. Keep every custom size/rule and the original transparent padding.
    }
    TArray<FString> ChangedComponents;
    if (Apply && OldGraph && NewMaterial) { Bindings=FAAWadNativeImport::RebindShieldFrame(*World,*OldMaterial,*NewMaterial,&ChangedComponents); }
    TArray<TSharedPtr<FJsonValue>> ComponentPaths;for (const auto& Path:ChangedComponents) { ComponentPaths.Add(MakeShared<FJsonValueString>(Path)); }
    Report->SetArrayField(TEXT("changed_components"),ComponentPaths);
    int32 Remaining=0;
    for (TActorIterator<AActor> Actor(World);Actor;++Actor)
    {
        TInlineComponentArray<UStaticMeshComponent*> Meshes;Actor->GetComponents(Meshes);
        for (auto* Mesh:Meshes) { for (int32 Slot=0;Slot<Mesh->GetNumMaterials();++Slot)
        { Remaining+=OldMaterial && Mesh->GetMaterial(Slot)==OldMaterial; } }
    }
    Report->SetBoolField(TEXT("old_pixels_valid"),OldPixels);Report->SetBoolField(TEXT("old_graph_valid"),OldGraph);
    Report->SetNumberField(TEXT("icons"),Icons);Report->SetNumberField(TEXT("world_refs"),Worlds);Report->SetNumberField(TEXT("actor_bindings"),Bindings);
    Report->SetNumberField(TEXT("preserved_overrides"),Preserved);Report->SetNumberField(TEXT("remaining_old_component_refs"),Remaining);
    Report->SetArrayField(TEXT("catalog_after"),ShieldCatalogReport(*Catalog));Report->SetStringField(TEXT("nonart_after"),ShieldNonArtState(*Catalog));
    if (Report->GetStringField(TEXT("nonart_before"))!=Report->GetStringField(TEXT("nonart_after"))) { return false; }
    if (Apply)
    {
        FAssetCompilingManager::Get().FinishAllCompilation();
        for (auto* Asset:Import.AssetsToSave) { if (!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())) { return false; } }
        if ((Icons || Worlds) && !SaveAsset(*Catalog,*FPackageName::GetAssetPackageExtension())) { return false; }
        if (Bindings && !SaveAsset(*World,*FPackageName::GetMapPackageExtension())) { return false; }
    }
    const FString File=FPaths::ProjectSavedDir()/TEXT("ReviewArtifacts/ShieldInitialFrame")/(FPackageName::GetShortName(MapPackage)+TEXT(".json"));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);FString Json;FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json));
    if (!FFileHelper::SaveStringToFile(Json,*File)) { return false; }
    Output.Logf(TEXT("Shield initial-frame %s: icons%d worldrefs%d actorbindings%d preserved%d remaining component refs%d. Report%s"),
        Apply?TEXT("refresh"):TEXT("audit"),Icons,Worlds,Bindings,Preserved,Remaining,*File);
    return true;
}

bool RefreshNativeWadPackedEncounterFamilies(const FString& MapPackage,FOutputDevice& Output)
{
    const int32 Types[]={16368,24560,33803,37886,54268};
    const FString Name=FPackageName::GetShortName(MapPackage);
    const TMap<FString,TArray<int32>> Expected={
        {TEXT("L153"),{0,0,0,2,0}},{TEXT("L231"),{10,1,0,0,0}},
        {TEXT("L75"),{7,0,0,0,0}},{TEXT("L10"),{0,15,0,0,0}},
        {TEXT("L51"),{0,0,22,0,0}},{TEXT("L44"),{0,0,0,5,0}},{TEXT("L61"),{0,0,0,3,1}}};
    const auto* Counts=Expected.Find(Name);const auto* Map=UDoomWadLoader::GetLastWadMapData();
    if (!Map || !Counts || !MapPackage.StartsWith(TEXT("/Game/Maps/")) || !FPackageName::IsValidLongPackageName(MapPackage)
        || !FPackageName::DoesPackageExist(MapPackage)) { Output.Log(TEXT("Packed-family refresh needs its original audited MAP and existing native package."));return false; }
    for (int32 I=0;I<UE_ARRAY_COUNT(Types);++I)
    {
        const int32 Actual=Map->Things.FilterByPredicate([&](const auto& T){return uint16(T.Type)==Types[I];}).Num();
        if (Actual!=(*Counts)[I]) { Output.Log(TEXT("Packed-family source counts changed; refusing an unaudited import."));return false; }
    }
    auto* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+Name));
    auto* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if (!Level || (World->WorldType!=EWorldType::Editor && World->WorldType!=EWorldType::Inactive)) { return false; }
    FAAWadNativeImport Import;Import.AssetRoot=MapPackage+TEXT("_Assets");
    const FString Wad=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe")/(Name+TEXT(".MAP"));
    if (!Import.InstallCampaignCreatures(*World,*Level,*Map,Wad,Output,false,Types)) { return false; }
    TMap<int32,int32> Found;TSet<FName> Identities;
    for (TActorIterator<ANativeWadGuardian> Enemy(World);Enemy;++Enemy)
    {
        if (!MakeArrayView(Types).Contains(Enemy->GetSourceType())) { continue; }
        if (Enemy->Tags.IsEmpty() || Identities.Contains(Enemy->Tags[0])) { Output.Log(TEXT("Packed-family checkpoint identity is missing or duplicated."));return false; }
        Identities.Add(Enemy->Tags[0]);++Found.FindOrAdd(Enemy->GetSourceType());
    }
    for (int32 I=0;I<UE_ARRAY_COUNT(Types);++I) { if (Found.FindRef(Types[I])!=(*Counts)[I]) { Output.Log(TEXT("Packed-family refresh would retain duplicate or missing actors."));return false; } }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (auto* Asset:Import.AssetsToSave) { if (!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())) { return false; } }
    if (!SaveAsset(*World,*FPackageName::GetMapPackageExtension())) { return false; }
    Output.Logf(TEXT("Restored exact packed encounters in%s: bronze%d silver%d mithril%d obsidian%d Mattan%d; retained scripts, generators, quest pickups and all geometry."),
        *Name,(*Counts)[0],(*Counts)[1],(*Counts)[2],(*Counts)[3],(*Counts)[4]);return true;
}

#endif


#if WITH_EDITOR
bool RefreshNativeWadMapBehaviors(const FString& MapPackage,const FString& WadPath,FOutputDevice& Output)
{
    const FDoomWadMapData* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||!MapPackage.StartsWith(TEXT("/Game/"))||!FPackageName::DoesPackageExist(MapPackage)) { return false; }
    UWorld* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    ANativeWadLevel* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)) { return false; }
    FAAWadNativeImport Import;Import.AssetRoot=MapPackage+TEXT("_Assets");
    // Initialize transient topology without changing any serialized geometry.
    FWadWallLine Scratch;Level->GetWallLine(0,Scratch);
    UStaticMesh* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if(!Plane) { return false; }
    for(int32 Id=0;Id<Map->Things.Num();++Id)
    {
        const auto& Thing=Map->Things[Id];if(Thing.Type!=88&&Thing.Type!=89&&Thing.Type!=31) { continue; }
        const FString Resource=Thing.Type==88?TEXT("FIRE"):Thing.Type==89?TEXT("GAS"):TEXT("FIREBALL");
        FWadSceneryDefinition Definition;
        if(!Import.ImportSceneryDefinition(Resource,Definition)) { return false; }
        Definition.bPassable=true;
        const int32 Sector=Level->FindWadSector(FVector2D(Thing.X,Thing.Y));
        if(Sector==INDEX_NONE) { return false; }
        const FVector Position=Level->GetActorLocation()+FVector(Thing.X,Thing.Y,Level->GetWalkingHeight(Sector));
        const FString Label=FString::Printf(TEXT("WAD Source Hazard Thing %d"),Id);
        auto* Hazard=Import.ImportTaggedActor<ANativeWadMapHazard>(*World,Position,FRotator(0,Thing.Angle*45.0,0),*Label);
        if(!Hazard) { return false; }
        Hazard->Configure(*Level,Plane,Definition,Sector,Id,false,Thing.Type);
        Hazard->SetActorEnableCollision(false);
    }
    if(FPackageName::GetShortName(MapPackage)==TEXT("L30"))
    {
        auto* Hud=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
        if(!Hud) { return false; }
        const TMap<int32,FString> Resources={{82,TEXT("EFXA")},{83,TEXT("EFXB")},{85,TEXT("EFXD")},{86,TEXT("EFXE")},{87,TEXT("EFXF")},{97,TEXT("EFXN")},{98,TEXT("EFXO")}};
        for(const auto& Resource:Resources)
        { if(!Import.ImportSceneryDefinition(Resource.Value,Hud->ProjectileImpactArt.FindOrAdd(Resource.Key))) { return false; } }
        if(!NativeWadSpellFeedback::ImportCatalogSamples(*Hud,Output)||!SaveAsset(*Hud,*FPackageName::GetAssetPackageExtension())) { return false; }
    }
    Level->SourceCeilingLimits.Reset();
    // Original object traversal overwrites the absolute sector limit; moving
    // floors later must not move this authored limit.
    for(const FWadThing& Thing:Map->Things)
    {
        if(Thing.Type!=1520) { continue; }
        const int32 Sector=Level->FindWadSector(FVector2D(Thing.X,Thing.Y));
        if(!Map->Sectors.IsValidIndex(Sector)) { return false; }
        Level->SourceCeilingLimits.Add(Sector,double(Map->Sectors[Sector].FloorHeight)+Thing.Flags);
    }
    if(FPackageName::GetShortName(MapPackage)==TEXT("L301"))
    {
        const int32 Types[]={200};
        if(!Import.InstallCampaignCreatures(*World,*Level,*Map,WadPath,Output,false,Types)) { return false; }
    }
    for(int32 Type:{31,88,89})
    {
        const int32 Expected=Map->Things.FilterByPredicate([&](const FWadThing& Thing){return Thing.Type==Type;}).Num();
        TSet<int32> Ids;int32 Count=0;
        for(TActorIterator<ANativeWadMapHazard> It(World);It;++It)
        { if(It->GetSourceType()==Type) { ++Count;Ids.Add(It->GetSourceThingId()); } }
        Output.Logf(TEXT("Source hazard census %s type %d: expected %d, actual %d, distinct authored IDs %d."),*MapPackage,Type,Expected,Count,Ids.Num());
        if(Count!=Expected||Ids.Num()!=Count) { return false; }
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for(UObject* Asset:Import.AssetsToSave) { if(!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())) { return false; } }
    return SaveAsset(*World,*FPackageName::GetMapPackageExtension());
}

#endif

#if WITH_EDITOR
bool RefreshNativeWadTranslucentEffects(const FString& MapPackage,const FString& WadPath,const FString& ReportPath,FOutputDevice& Output)
{
    const auto* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||!MapPackage.StartsWith(TEXT("/Game/Maps/"))||!FPackageName::DoesPackageExist(MapPackage)){return false;}
    auto* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    auto* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
    struct FMissing {int32 Id,Sector;};TArray<FMissing> Missing;TSet<UMaterial*> Materials;
    TMap<int32,int32> Census;int32 Existing=0;
    FWadScenerySource Elmark;FString Error;
    if(!NativeWadScenerySource::Load(TEXT("ELMARK"),Elmark,Error)||Elmark.Attributes!=0x0141||Elmark.MoveAttributes!=0x0500
       ||Elmark.Radius!=0||Elmark.Frames.Num()!=8||Elmark.FrameTicks!=6){Output.Log(*Error);return false;}
    // Reject ambiguous identities and custom/noncanonical parents before any
    // graph/actor write. Existing actor/component/definition data is untouched.
    for(int32 Id=0;Id<Map->Things.Num();++Id)
    {
        const auto& Thing=Map->Things[Id];if(Thing.Type!=88&&Thing.Type!=89&&Thing.Type!=834){continue;}
        ++Census.FindOrAdd(Thing.Type);ANativeWadScenery* Found=nullptr;
        for(TActorIterator<ANativeWadScenery> It(World);It;++It)
        {
            if(It->GetSourceThingId()!=Id){continue;}
            if(Found||It->GetSourceType()!=Thing.Type){Output.Log(TEXT("Ambiguous original translucent effect identity; no writes performed."));return false;}
            Found=*It;
        }
        if(!Found)
        {
            if(Thing.Type!=834){Output.Log(TEXT("Expected existing source cloud is absent; run map behavior preparation first."));return false;}
            int32 Sector=INDEX_NONE;bool Fallback=false;
            if(!NativeWadScenerySource::ResolveMountSector(WadPath,FIntPoint(Thing.X,Thing.Y),Sector,Fallback,Error)||!Map->Sectors.IsValidIndex(Sector))
            {Output.Log(*Error);return false;}
            Missing.Add({Id,Sector});continue;
        }
        ++Existing;const auto& Definition=Found->GetSceneryDefinition();
        if(Definition.SourceAttributes!=0x0141||!Definition.bPassable||Definition.Frames.IsEmpty())
        {Output.Log(TEXT("Original translucent effect flags/frames differ; no writes performed."));return false;}
        if(Thing.Type==834&&(Definition.SourceMoveAttributes!=Elmark.MoveAttributes||Definition.Frames.Num()!=8||Definition.FrameTicks!=6))
        {Output.Log(TEXT("Existing ELMARK source definition differs; no writes performed."));return false;}
        for(const auto& Frame:Definition.Frames)for(const auto& View:Frame.Views)
        {
            bool Changed=false;auto* Material=Cast<UMaterial>(View.Material);
            if(!Material||!ConfigureNativeWadEffectTranslucency(*Material,Changed,false))
            {Output.Log(TEXT("Artist/noncanonical effect parent preserved; refresh refused before writes."));return false;}
            Materials.Add(Material);
        }
    }
    FAAWadNativeImport Import;Import.AssetRoot=MapPackage+TEXT("_Assets");
    if(!Missing.IsEmpty())
    {
        FWadSceneryDefinition Definition;
        if(!Import.ImportSceneryDefinition(TEXT("ELMARK"),Definition)){return false;}
        auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));if(!Plane){return false;}
        for(const auto& Placement:Missing)
        {
            const auto& Thing=Map->Things[Placement.Id];const FString Tag=FString::Printf(TEXT("WAD Scenery Thing %d"),Placement.Id);
            auto* Prop=Import.ImportSliceThing<ANativeWadScenery>(*World,*Map,Placement.Id,0.0,*Tag);if(!Prop){return false;}
            Prop->Configure(*Level,Plane,Definition,Placement.Sector,Placement.Id,false,834);
        }
    }
    TArray<TSharedPtr<FJsonValue>> ChangedPaths;int32 ChangedCount=0;
    for(auto* Material:Materials)
    {
        bool Changed=false;if(!ConfigureNativeWadEffectTranslucency(*Material,Changed)){return false;}
        if(Changed){Import.QueueSave(*Material);ChangedPaths.Add(MakeShared<FJsonValueString>(Material->GetPathName()));++ChangedCount;}
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for(auto* Asset:Import.AssetsToSave){if(!SaveAsset(*Asset,*FPackageName::GetAssetPackageExtension())){return false;}}
    if(!Missing.IsEmpty()&&!SaveAsset(*World,*FPackageName::GetMapPackageExtension())){return false;}
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),true);Report->SetStringField(TEXT("map"),MapPackage);
    Report->SetNumberField(TEXT("fire_clouds"),Census.FindRef(88));Report->SetNumberField(TEXT("poison_clouds"),Census.FindRef(89));
    Report->SetNumberField(TEXT("elmark_effects"),Census.FindRef(834));Report->SetNumberField(TEXT("elmark_created"),Missing.Num());
    Report->SetNumberField(TEXT("existing_actors_untouched"),Existing);Report->SetNumberField(TEXT("materials_changed"),ChangedCount);
    Report->SetArrayField(TEXT("changed_materials"),ChangedPaths);Report->SetBoolField(TEXT("map_saved"),!Missing.IsEmpty());
    Report->SetStringField(TEXT("presentation"),TEXT("Native half-alpha, original no-shading/passability/frame/rooting. Destination-indexed TRANSLUC.DAT remains unimplemented."));
    FString Json;if(!FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Json))){return false;}
    return IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true)&&FFileHelper::SaveStringToFile(Json,*ReportPath);
}

bool RefreshNativeWadDayNightCreatures(const FString& MapPackage,const FString& WadPath,FOutputDevice& Output)
{
    const FString Name=FPackageName::GetShortName(MapPackage);
    const FDoomWadMapData* Map=UDoomWadLoader::GetLastWadMapData();
    if(!Map||(Name!=TEXT("L301")&&Name!=TEXT("L531"))||!FPackageName::DoesPackageExist(MapPackage)){return false;}
    TArray<FString> Metadata;
    if(!FFileHelper::LoadFileToStringArray(Metadata,*FPaths::ChangeExtension(WadPath,TEXT("I")))||Metadata.Num()<3
       ||Metadata[2].TrimStartAndEnd()!=TEXT("1")){Output.Log(TEXT("Expected original MAP_SPECIAL_DAY_NIGHT_CREATURES metadata."));return false;}
    UWorld* World=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+Name));
    ANativeWadLevel* Level=World?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
    TMap<FName,uint16> AccData;TSet<int32> Seen;int32 Day=0,Night=0;
    for(TActorIterator<ANativeWadGuardian> It(World);It;++It)
    {
        int32 SourceId=INDEX_NONE;
        for(const FName Tag:It->Tags)
        {
            const FString Text=Tag.ToString();const int32 Split=Text.Find(TEXT("Thing "),ESearchCase::CaseSensitive,ESearchDir::FromEnd);
            int32 Parsed=INDEX_NONE;
            if(Split!=INDEX_NONE&&LexTryParseString(Parsed,*Text.Mid(Split+6)))
            {if(SourceId!=INDEX_NONE&&SourceId!=Parsed){Output.Log(TEXT("Ambiguous authored creature source ID."));return false;}SourceId=Parsed;}
        }
        if(!Map->Things.IsValidIndex(SourceId)||It->Tags.IsEmpty()||Seen.Contains(SourceId))
        {Output.Logf(TEXT("Day/night refresh cannot bind original creature %s without changing its checkpoint tag."),*It->GetName());return false;}
        const FWadThing& Thing=Map->Things[SourceId];
        if(It->GetSourceType()>0&&uint16(It->GetSourceType())!=uint16(Thing.Type))
        {Output.Log(TEXT("Day/night original type conflicts with current creature identity."));return false;}
        if(AccData.Contains(It->Tags[0]))
        {Output.Logf(TEXT("Duplicate primary checkpoint identity %s; day/night metadata was not changed."),*It->Tags[0].ToString());return false;}
        Seen.Add(SourceId);AccData.Add(It->Tags[0],uint16(Thing.Flags));
        if(Thing.Flags==0){++Day;}else{++Night;}
    }
    if(AccData.IsEmpty()){Output.Log(TEXT("No source creature bindings found."));return false;}
    Level->Modify();Level->ConfigureSourceDayNightCreatures(true,AccData);
    Output.Logf(TEXT("Day/night source metadata %s: %d day, %d night, %d unchanged checkpoint identities; no geometry/material/position edits."),*Name,Day,Night,AccData.Num());
    return SaveAsset(*World,*FPackageName::GetMapPackageExtension());
}
#endif

#if WITH_EDITOR
bool RefreshNativeWadStoredDoorUnlock(const FString& MapPackage,FOutputDevice& Output)
{
    if(MapPackage!=TEXT("/Game/Maps/L44")||!FPackageName::DoesPackageExist(MapPackage)){return false;}
    UWorld* World=LoadObject<UWorld>(nullptr,TEXT("/Game/Maps/L44.L44"));
    const FDoomWadMapData* Map=UDoomWadLoader::GetLastWadMapData();
    ANativeWadLevel* Level=World&&Map?FAAWadNativeImport::FindMatchingLevel(*World,*Map):nullptr;
    if(!Level||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
    TArray<FWadScriptActivity> Parsed;const int32 Entries[]={2};
    const FString Path=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S44.SRP");
    if(!ImportWadScriptActivities(Path,Entries,Map->Sectors.Num(),Map->Sides.Num(),Parsed,Output)){return false;}
    const auto* Source=Parsed.FindByPredicate([](const auto& A){return A.Id==2;});
    if(!Source||Source->Commands.Num()!=2||Source->Commands[0].Operation!=EWadScriptOperation::UnlockDoor
       ||Source->Commands[0].Left.bVariable||Source->Commands[0].Left.Value!=43
       ||Source->Commands[1].Operation!=EWadScriptOperation::Message
       ||Source->Commands[1].Text!=TEXT("You somehow feel less burdened."))
    {Output.Log(TEXT("Original stored L44 activity2 changed; refusing an unaudited script replacement."));return false;}
    const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));
    if(!Property){return false;}
    auto& Activities=*Property->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);
    if(auto* Existing=Activities.FindByPredicate([](const auto& A){return A.Id==2;}))
    {
        if(!FWadScriptActivity::StaticStruct()->CompareScriptStruct(Existing,Source,0))
        {Output.Log(TEXT("Stored activity2 has a user edit; preserving it rather than overwriting."));return false;}
    }
    else{Level->Modify();Activities.Add(*Source);}
    Output.Log(TEXT("Stored L44 activity2 DoorUnlock43 and original message imported; no trigger, jump or completion reference was created."));
    return SaveAsset(*World,*FPackageName::GetMapPackageExtension());
}
#endif

#if WITH_EDITOR
bool VerifyNativeWadArrivalRules(const FString& Package,const FString& Report,FOutputDevice& Output)
{
    const FString Name=FPackageName::GetShortName(Package);
    auto* World=LoadObject<UWorld>(nullptr,*(Package+TEXT(".")+Name));
    if(!World||(World->WorldType!=EWorldType::Editor&&World->WorldType!=EWorldType::Inactive)){return false;}
    TActorIterator<ANativeWadLevel> It(World);if(!It){return false;}auto* Level=*It;++It;if(It){return false;}
    FString Json;
    if(Name==TEXT("L301")||Name==TEXT("L531"))
    {
        const auto* Enabled=FindFProperty<FBoolProperty>(ANativeWadLevel::StaticClass(),TEXT("bSourceDayNightCreatures"));
        const auto* Data=FindFProperty<FMapProperty>(ANativeWadLevel::StaticClass(),TEXT("SourceDayNightCreatureAccData"));
        if(!Enabled||!Data||!Enabled->GetPropertyValue_InContainer(Level)){return false;}
        const auto& Values=*Data->ContainerPtrToValuePtr<TMap<FName,uint16>>(Level);
        const auto* Source=UDoomWadLoader::GetLastWadMapData();if(!Source||Values.IsEmpty()){return false;}
        int32 Day=0,Night=0,Count=0;TSet<FName> Seen;
        for(TActorIterator<ANativeWadGuardian> Creature(World);Creature;++Creature)
        {
            if(Creature->Tags.IsEmpty()||Seen.Contains(Creature->Tags[0])){return false;}
            int32 Id=INDEX_NONE;
            for(const auto Tag:Creature->Tags)
            {const FString Text=Tag.ToString();const int32 Split=Text.Find(TEXT("Thing "),ESearchCase::CaseSensitive,ESearchDir::FromEnd);if(Split!=INDEX_NONE){LexTryParseString(Id,*Text.Mid(Split+6));}}
            if(!Source->Things.IsValidIndex(Id)){return false;}
            const auto* AccData=Values.Find(Creature->Tags[0]);if(!AccData||*AccData!=Source->Things[Id].Flags){return false;}
            Seen.Add(Creature->Tags[0]);++Count;if(*AccData==0){++Day;}else{++Night;}
        }
        if(Count!=Values.Num()){return false;}
        Json=FString::Printf(TEXT("{\"passed\":true,\"authored_creatures\":%d,\"day\":%d,\"night\":%d}"),Count,Day,Night);
    }
    else if(Name==TEXT("L44"))
    {
        const auto* Property=FindFProperty<FArrayProperty>(ANativeWadLevel::StaticClass(),TEXT("ImportedActivities"));if(!Property){return false;}
        const auto& Activities=*Property->ContainerPtrToValuePtr<TArray<FWadScriptActivity>>(Level);
        const auto* A=Activities.FindByPredicate([](const auto& V){return V.Id==2;});
        TArray<FWadScriptActivity> Parsed;const int32 Entries[]={2};
        const FString SourcePath=FPaths::ProjectDir()/TEXT("Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/S44.SRP");
        if(!ImportWadScriptActivities(SourcePath,Entries,4096,4096,Parsed,Output)){return false;}
        const auto* SourceBody=Parsed.FindByPredicate([](const auto& Body){return Body.Id==2;});
        if(!A||!SourceBody||SourceBody->Commands.Num()!=2
           ||SourceBody->Commands[0].Operation!=EWadScriptOperation::UnlockDoor
           ||SourceBody->Commands[0].Left.bVariable||SourceBody->Commands[0].Left.Value!=43
           ||SourceBody->Commands[1].Operation!=EWadScriptOperation::Message
           ||SourceBody->Commands[1].Text!=TEXT("You somehow feel less burdened.")
           ||!FWadScriptActivity::StaticStruct()->CompareScriptStruct(A,SourceBody,0)){return false;}
        Json=TEXT("{\"passed\":true,\"stored_activity\":2,\"door\":43,\"commands\":2,\"exact_source_body\":true}");
    }
    else{return false;}
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Report),true);
    return FFileHelper::SaveStringToFile(Json,*Report);
}

namespace
{
bool ItemPalettePixels(UTexture2D* Texture,const FWadAuthoredItem& Item,bool Colored,EWadArtPalette Domain)
{
    if(!Texture||Texture->Source.GetFormat()!=TSF_BGRA8||Texture->Source.GetNumMips()!=1||!Texture->SRGB
        ||Texture->Filter!=TF_Nearest||Texture->MipGenSettings!=TMGS_NoMipmaps||Texture->AddressX!=TA_Clamp||Texture->AddressY!=TA_Clamp){return false;}
    FIntPoint Size;TArray<FColor> Pixels;TArray64<uint8> Actual;
    const TConstArrayView<uint8> Table=Colored?MakeArrayView(Item.ColorTable):TConstArrayView<uint8>();
    if(!LoadWadSprite(Item.Picture,Size,Pixels,Table,Domain)||Texture->Source.GetSizeX()!=Size.X||Texture->Source.GetSizeY()!=Size.Y
        ||!Texture->Source.GetMipData(Actual,0)||Actual.Num()!=int64(Pixels.Num())*sizeof(FColor)
        ||FMemory::Memcmp(Actual.GetData(),Pixels.GetData(),Actual.Num())){return false;}
    return true;
}
bool ItemPaletteMaterial(UMaterialInterface* Interface,const FWadAuthoredItem& Item,bool Colored)
{
    auto* M=Cast<UMaterial>(Interface);
    if(!M||M->MaterialDomain!=MD_Surface||M->BlendMode!=BLEND_Masked||!M->TwoSided||M->bDisableDepthTest||M->bUseMaterialAttributes
        ||M->OpacityMaskClipValue!=GetDefault<UMaterial>()->OpacityMaskClipValue){return false;}
    UTexture2D* Texture=nullptr;UMaterialExpressionTextureSample* Sample=nullptr;int32 Samples=0;
    for(UMaterialExpression* E:M->GetExpressionCollection().Expressions)
    {if(auto* S=Cast<UMaterialExpressionTextureSample>(E)){++Samples;Sample=S;Texture=Cast<UTexture2D>(S->Texture);
        if(S->Coordinates.Expression||S->ConstCoordinate!=0||S->SamplerType!=SAMPLERTYPE_Color||S->SamplerSource!=SSM_FromTextureAsset){return false;}}}
    if(Samples!=1||(!ItemPalettePixels(Texture,Item,Colored,EWadArtPalette::WorldStandard)
        &&(Colored||!ItemPalettePixels(Texture,Item,Colored,EWadArtPalette::InterfaceGame)))){return false;}
    for(int32 P=0;P<MP_MAX;++P)
    {auto* Input=M->GetExpressionInputForProperty(EMaterialProperty(P));if(Input&&Input->Expression&&P!=MP_EmissiveColor&&P!=MP_OpacityMask){return false;}}
    const auto* E=M->GetEditorOnlyData();auto* Multiply=Cast<UMaterialExpressionMultiply>(E->EmissiveColor.Expression);
    if(!Multiply||Multiply->A.Expression!=Sample||Multiply->A.OutputIndex!=0||E->EmissiveColor.OutputIndex!=0
        ||E->OpacityMask.Expression!=Sample||E->OpacityMask.OutputIndex!=4){return false;}
    if(!Multiply->B.Expression){return Multiply->ConstB==0.35f&&M->GetExpressionCollection().Expressions.Num()==2;}
    const auto* Lerp=Cast<UMaterialExpressionLinearInterpolate>(Multiply->B.Expression);
    const auto* Value=Lerp?Cast<UMaterialExpressionScalarParameter>(Lerp->B.Expression):nullptr;
    const auto* Enable=Lerp?Cast<UMaterialExpressionScalarParameter>(Lerp->Alpha.Expression):nullptr;
    return Lerp&&Value&&Enable&&!Lerp->A.Expression&&Lerp->ConstA==0.35f
        &&Value->ParameterName==TEXT("WadSpriteSectorEmission")&&Enable->ParameterName==TEXT("WadSpriteSectorEnabled")
        &&Value->bUseCustomPrimitiveData&&Enable->bUseCustomPrimitiveData&&Value->PrimitiveDataIndex==5&&Enable->PrimitiveDataIndex==6
        &&Value->DefaultValue==0.35f&&Enable->DefaultValue==0&&M->GetExpressionCollection().Expressions.Num()==5;
}
FString ItemPaletteNonArt(UNativeWadHudData& Catalog,const TSet<int32>& Types)
{
    auto Details=Catalog.ItemDetails;auto Icons=Catalog.Items;
    for(int32 Type:Types){if(auto* D=Details.Find(Type)){D->WorldMaterial.Reset();}Icons.Remove(Type);}
    FString Text;for(TFieldIterator<FProperty> P(Catalog.GetClass());P;++P)
    {if(P->HasAnyPropertyFlags(CPF_Transient)){continue;}Text+=P->GetName()+TEXT("=");
        const void* Value=P->GetName()==TEXT("ItemDetails")?static_cast<const void*>(&Details):P->GetName()==TEXT("Items")?static_cast<const void*>(&Icons):P->ContainerPtrToValuePtr<void>(&Catalog);
        P->ExportTextItem_Direct(Text,Value,nullptr,&Catalog,PPF_None);Text+=TEXT("\n");}
    return Text;
}
bool SaveItemPaletteAsset(UObject& Asset,bool Map,FOutputDevice& Output)
{
    auto* Package=Asset.GetOutermost();const FString File=FPackageName::LongPackageNameToFilename(Package->GetName(),Map?FPackageName::GetMapPackageExtension():FPackageName::GetAssetPackageExtension());
    // Loaded texture source bulk data can retain its old package reader on
    // Windows. Fully load exports, then detach the linker (which first loads
    // and detaches attached bulk data). Never regenerate pixels to release it.
    Package->FullyLoad();
    for(int32 Attempt=0;Attempt<2;++Attempt)
    {
        ResetLoaders(Package);
        FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
        FStringOutputDevice Errors;Args.Error=&Errors;
        if(UPackage::SavePackage(Package,&Asset,*File,Args)){return true;}
        Output.Logf(TEXT("Item palette save attempt %d refused for %s: %s"),Attempt+1,*File,*Errors);
    }
    Output.Logf(TEXT("Item palette refresh stopped after two nonfatal save refusals for %s; existing source pixels were not regenerated."),*File);
    return false;
}
}

bool RefreshNativeWadItemPaletteArt(const FString& MapPackage,const FString& ReportPath,bool Apply,FOutputDevice& Output)
{
    if(!MapPackage.StartsWith(TEXT("/Game/Maps/L"))||!FPackageName::DoesPackageExist(MapPackage)||ReportPath.IsEmpty()
        ||!FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(ReportPath),FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()))){return false;}
    auto* W=LoadObject<UWorld>(nullptr,*(MapPackage+TEXT(".")+FPackageName::GetShortName(MapPackage)));
    auto* C=LoadObject<UNativeWadHudData>(nullptr,UNativeWadHudData::ObjectPath);
    if(!W||W->IsGameWorld()||!C){return false;}
    TSet<int32> Types;for(const auto& P:C->ItemDetails){if(P.Key>=4096){Types.Add(P.Key);}}
    TMap<int32,FWadAuthoredItem> Items;if(!ReadWadAuthoredItems(Types,Items,Output)||Items.Num()!=Types.Num()){return false;}
    const FString Before=ItemPaletteNonArt(*C,Types);FAAWadNativeImport Import;Import.AssetRoot=TEXT("/Game/WadInterface/Inventory");
    TArray<TSharedPtr<FJsonValue>> Rows;bool MapChanged=false,CatalogChanged=false;int32 Overrides=0;
    for(const auto& P:Items)
    {
        const int32 Type=P.Key;const auto& Item=P.Value;auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("type"),Type);Row->SetStringField(TEXT("asset"),Item.AssetName());
        FWadArtRequest Request;if(!ReadWadItemArtRequest(Type,Item.Picture,Request,Output)){return false;}
        const FString IconPackage=Import.AssetRoot/TEXT("Things/T_")+Item.AssetName();
        auto* Icon=LoadObject<UTexture2D>(nullptr,*(IconPackage+TEXT(".T_")+Item.AssetName()),nullptr,LOAD_NoWarn|LOAD_Quiet);
        auto* Material=LoadObject<UMaterial>(nullptr,*(Item.WorldMaterialPackage()+TEXT(".M_")+Item.AssetName()),nullptr,LOAD_NoWarn|LOAD_Quiet);
        if((Icon&&!ItemPalettePixels(Icon,Item,true,EWadArtPalette::InterfaceGame))||(Material&&!ItemPaletteMaterial(Material,Item,true)))
        {Output.Logf(TEXT("Existing palette destination override preserved for item %d; refusing replacement."),Type);return false;}
        if(Apply)
        {
            if(!Icon){Icon=Import.InterfaceIcon(Item.AssetName(),Item.Picture,Item.ColorTable,Type);}
            if(!Material){Material=Import.SpriteMaterialRequest(Request);}
            if(!Icon||!Material){return false;}
            FString Reason;bool Changed=false;
            if(!NativeWadSpriteLighting::UpgradeMaterial(*Material,Reason,Changed)){return false;}
            if(Changed){Import.QueueSave(*Material);}
        }
        auto* OldIcon=C->Items.FindRef(Type).Get();auto* D=C->ItemDetails.Find(Type);
        auto* OldMaterial=D?D->WorldMaterial.LoadSynchronous():nullptr;
        const bool IconOriginal=OldIcon&&ItemPalettePixels(OldIcon,Item,false,EWadArtPalette::InterfaceGame);
        const bool WorldOriginal=!OldMaterial||ItemPaletteMaterial(OldMaterial,Item,false);
        Row->SetBoolField(TEXT("icon_original"),IconOriginal);Row->SetBoolField(TEXT("world_original"),WorldOriginal);
        Row->SetStringField(TEXT("icon_before"),GetPathNameSafe(OldIcon));Row->SetStringField(TEXT("world_before"),GetPathNameSafe(OldMaterial));
        if(OldIcon!=Icon&&IconOriginal&&Apply){C->Modify();C->Items.Add(Type,Icon);CatalogChanged=true;}
        else if(!IconOriginal&&OldIcon!=Icon){++Overrides;}
        if(D&&OldMaterial!=Material&&WorldOriginal&&Apply){C->Modify();D->WorldMaterial=Material;CatalogChanged=true;}
        else if(!WorldOriginal&&OldMaterial!=Material){++Overrides;}
        TMap<UMaterialInterface*,bool> Cache;
        const auto Original=[&](UMaterialInterface* M)
        {if(!M||M==Material){return false;}if(const auto* Found=Cache.Find(M)){return *Found;}const bool Valid=ItemPaletteMaterial(M,Item,false);Cache.Add(M,Valid);return Valid;};
        TArray<FString> ChangedComponents;
        const int32 Bindings=FAAWadNativeImport::RebindItemPalette(*W,Type,Material,Original,Apply,ChangedComponents);MapChanged|=Apply&&Bindings>0;
        TArray<TSharedPtr<FJsonValue>> ComponentRows;for(const auto& Name:ChangedComponents){ComponentRows.Add(MakeShared<FJsonValueString>(Name));}
        Row->SetArrayField(TEXT("changed_components"),ComponentRows);
        Row->SetNumberField(TEXT("actor_bindings"),Bindings);Row->SetStringField(TEXT("icon_after"),GetPathNameSafe(C->Items.FindRef(Type).Get()));
        Row->SetStringField(TEXT("world_after"),D?D->WorldMaterial.ToSoftObjectPath().ToString():FString());Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    if(Before!=ItemPaletteNonArt(*C,Types)){return false;}
    if(Apply)
    {
        FAssetCompilingManager::Get().FinishAllCompilation();
        for(auto* A:Import.AssetsToSave){if(!SaveItemPaletteAsset(*A,false,Output)){return false;}}
        if(CatalogChanged&&!SaveItemPaletteAsset(*C,false,Output)){return false;}
        if(MapChanged&&!SaveItemPaletteAsset(*W,true,Output)){return false;}
    }
    auto Report=MakeShared<FJsonObject>();Report->SetBoolField(TEXT("passed"),true);Report->SetBoolField(TEXT("applied"),Apply);
    Report->SetStringField(TEXT("map"),MapPackage);Report->SetNumberField(TEXT("variants"),Items.Num());Report->SetNumberField(TEXT("overrides_preserved"),Overrides);
    Report->SetBoolField(TEXT("nonart_catalog_exact"),true);Report->SetArrayField(TEXT("items"),Rows);
    FString Text;return FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&Text))&&FFileHelper::SaveStringToFile(Text,*ReportPath);
}
#endif
