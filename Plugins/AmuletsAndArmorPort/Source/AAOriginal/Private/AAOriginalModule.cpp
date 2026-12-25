#include "NativeWadQuestReturnReview.h"
#include "NativeWadSpriteLightingReview.h"
#include "NativeWadSpriteLighting.h"
#include "NativeWadOriginalMusic.h"
#include "NativeWadMusicTransportReview.h"
#include "NativeWadVisualSurfaceReview.h"
#include "NativeWadThrowReview.h"
#include "NativeWadParityUIReview.h"
#include "NativeWadControlsReview.h"
#include "NativeWadControlsArtEditor.h"
#include "NativeWadItemFeedback.h"
#include "NativeWadWeaponAudio.h"
#include "NativeWadShippingReview.h"
#include "NativeWadReservedPalette.h"
#include "NativeWadReservedPaletteReview.h"
#include "NativeWadImpactReview.h"
#include "NativeWadTransitionReview.h"
#include "NativeWadTranslucentEffectReview.h"
#include "NativeWadSavePolicyReview.h"
#include "NativeWadSourcePickingReview.h"
#include "Modules/ModuleManager.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Misc/CoreDelegates.h"
#include "SceneViewExtension.h"
#include "Algo/AnyOf.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/Archive.h"
#include "Modules/ModuleManager.h"
#include "ImageUtils.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "DoomWadLoader.h"
#include "LegacyMapLoader.h"
#include "NativeWadImport.h"
#include "NativeWadLevel.h"
#include "NativeWadReview.h"
#include "NativeWadEquipmentJourneyReview.h"
#include "NativeWadTownLoopReview.h"
#include "NativeWadSourceLightingReview.h"
#include "SectorMeshBuilderActor.h"
#include "Engine/SceneCapture2D.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/TextureRenderTarget.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "EngineUtils.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "NativeWadEditor.h"
#endif

class FAAOriginalModule : public IModuleInterface, public FSelfRegisteringExec
{
    TSharedPtr<ISceneViewExtension, ESPMode::ThreadSafe> ExposureViewExtension;
    void RegisterExposureViewExtension()
    {
        ExposureViewExtension = CreateWadExposureViewExtension();
    }
public:
    virtual void StartupModule() override
    {
        NativeWadShippingReview::Start();
        if (GEngine && GEngine->ViewExtensions.IsValid()) { RegisterExposureViewExtension(); }
        else { FCoreDelegates::OnPostEngineInit.AddRaw(this, &FAAOriginalModule::RegisterExposureViewExtension); }
#if WITH_EDITOR
        if (GIsEditor && !IsRunningCommandlet())
        {
            RegisterNativeWadEditorTools();
        }
#endif
    }

    virtual void ShutdownModule() override
    {
        NativeWadShippingReview::Stop();
        FCoreDelegates::OnPostEngineInit.RemoveAll(this);
        ExposureViewExtension.Reset();
#if WITH_EDITOR
        if (GIsEditor && !IsRunningCommandlet())
        {
            UnregisterNativeWadEditorTools();
        }
#endif
    }

    static FString ResolvePathOrProjectRelative(FString InPath)
    {
        if (InPath.IsEmpty()) return InPath;
        if (FPaths::FileExists(InPath) || FPaths::DirectoryExists(InPath))
        {
            return FPaths::ConvertRelativePathToFull(InPath);
        }
        const FString ProjectRel = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / InPath);
        if (FPaths::FileExists(ProjectRel) || FPaths::DirectoryExists(ProjectRel))
        {
            return ProjectRel;
        }
        return InPath; // unchanged; will fail later with a clear message
    }

    static bool TryAutoPickWadFromDirectory(const FString& DirPath, FString& OutWad)
    {
        if (!FPaths::DirectoryExists(DirPath)) return false;
        TArray<FString> Files;
        IFileManager::Get().FindFilesRecursive(Files, *DirPath, TEXT("*.wad"), true, false);
        IFileManager::Get().FindFilesRecursive(Files, *DirPath, TEXT("*.WAD"), true, false);
        if (Files.Num() > 0)
        {
            // Prefer common names if present
            int32 BestIdx = 0;
            for (int32 i = 0; i < Files.Num(); ++i)
            {
                const FString Name = FPaths::GetCleanFilename(Files[i]).ToLower();
                if (Name == TEXT("doom.wad") || Name == TEXT("doom2.wad") || Name == TEXT("amulets.wad"))
                {
                    BestIdx = i; break;
                }
            }
            OutWad = Files[BestIdx];
            return true;
        }
        return false;
    }

    static FString SanitizeMapMarker(const FString& In)
    {
        FString M = In;
        // Strip extension if user typed e.g. L30.MAP
        if (M.EndsWith(TEXT(".map"), ESearchCase::IgnoreCase))
        {
            M = FPaths::GetBaseFilename(M);
        }
        return M;
    }

    // New: allow .map files that are actually WADs
    static bool LooksLikeWadFile(const FString& Path)
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 4)
        {
            return false;
        }
        const char* Sig = reinterpret_cast<const char*>(Bytes.GetData());
        return (FMemory::Memcmp(Sig, "IWAD", 4) == 0) || (FMemory::Memcmp(Sig, "PWAD", 4) == 0);
    }

    static void SetPixelSafe(TArray<FColor>& Pixels, int32 Width, int32 Height, int32 X, int32 Y, const FColor& Color)
    {
        if (X < 0 || Y < 0 || X >= Width || Y >= Height)
        {
            return;
        }
        Pixels[(Y * Width) + X] = Color;
    }

    static void DrawLine(TArray<FColor>& Pixels, int32 Width, int32 Height, int32 X0, int32 Y0, int32 X1, int32 Y1, const FColor& Color)
    {
        int32 DX = FMath::Abs(X1 - X0);
        int32 SX = X0 < X1 ? 1 : -1;
        int32 DY = -FMath::Abs(Y1 - Y0);
        int32 SY = Y0 < Y1 ? 1 : -1;
        int32 Err = DX + DY;

        while (true)
        {
            SetPixelSafe(Pixels, Width, Height, X0, Y0, Color);
            if (X0 == X1 && Y0 == Y1)
            {
                break;
            }

            const int32 E2 = 2 * Err;
            if (E2 >= DY)
            {
                Err += DY;
                X0 += SX;
            }
            if (E2 <= DX)
            {
                Err += DX;
                Y0 += SY;
            }
        }
    }

    static FColor MakeSectorColor(int32 SectorIndex)
    {
        const uint32 Seed = uint32(196613u * uint32(SectorIndex + 1));
        const uint8 R = uint8(96 + (Seed & 0x5F));
        const uint8 G = uint8(96 + ((Seed >> 7) & 0x5F));
        const uint8 B = uint8(96 + ((Seed >> 13) & 0x5F));
        return FColor(B, G, R, 255);
    }

    static bool WritePngToDisk(const FString& OutputPath, const TArray<FColor>& Pixels, int32 Width, int32 Height, FOutputDevice& Ar)
    {
        IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
        TSharedPtr<IImageWrapper> PngWriter = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
        if (!PngWriter.IsValid())
        {
            Ar.Log(TEXT("Failed to create PNG writer."));
            return false;
        }

        if (!PngWriter->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(FColor), Width, Height, ERGBFormat::BGRA, 8))
        {
            Ar.Log(TEXT("Failed to encode image pixels."));
            return false;
        }

        const TArray64<uint8>& Compressed = PngWriter->GetCompressed(100);
        const bool bLooksAbsolute = !FPaths::IsRelative(OutputPath)
            || OutputPath.Contains(TEXT(":/"))
            || OutputPath.Contains(TEXT(":\\"));
        const FString ResolvedOutput = bLooksAbsolute
            ? OutputPath
            : FPaths::ConvertRelativePathToFull(OutputPath);
        const FString OutputDir = FPaths::GetPath(ResolvedOutput);
        IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
        if (!PlatformFile.DirectoryExists(*OutputDir) && !PlatformFile.CreateDirectoryTree(*OutputDir))
        {
            Ar.Log(*FString::Printf(TEXT("Failed to create output directory: %s"), *OutputDir));
            return false;
        }

        TUniquePtr<FArchive> FileWriter(IFileManager::Get().CreateFileWriter(*ResolvedOutput));
        if (!FileWriter)
        {
            Ar.Log(*FString::Printf(TEXT("Failed to open PNG for write: %s"), *ResolvedOutput));
            return false;
        }

        FileWriter->Serialize((void*)Compressed.GetData(), Compressed.Num());
        FileWriter->Close();

        if (FileWriter->IsError() || !IFileManager::Get().FileExists(*ResolvedOutput))
        {
            Ar.Log(*FString::Printf(TEXT("Failed to write PNG: %s"), *ResolvedOutput));
            return false;
        }

        return true;
    }

    static bool ExportTopDownReviewImage(const FString& OutputPath, int32 ImageSize, int32 SectorFilter, FOutputDevice& Ar)
    {
        const FDoomWadMapData* Map = UDoomWadLoader::GetLastWadMapData();
        if (!Map || (SectorFilter != INDEX_NONE && !Map->Sectors.IsValidIndex(SectorFilter)))
        {
            Ar.Log(TEXT("Top-down review needs a loaded map and a valid sector ID."));
            return false;
        }
        if (ImageSize < 256 || ImageSize > 4096)
        {
            Ar.Log(TEXT("ImageSize must be between 256 and 4096."));
            return false;
        }

        TArray<FDoomWadSectorFootprint> Footprints;
        Footprints.SetNum(Map->Sectors.Num());
        FBox2D Bounds(ForceInit);
        int32 FilledSectorCount = 0;
        for (int32 SectorIndex = 0; SectorIndex < Footprints.Num(); ++SectorIndex)
        {
            if (SectorFilter != INDEX_NONE && SectorIndex != SectorFilter)
            {
                continue;
            }
            FDoomWadSectorFootprint& Footprint = Footprints[SectorIndex];
            if (!UDoomWadLoader::GetLastWadSectorFootprint(SectorIndex, Footprint))
            {
                Ar.Log(*FString::Printf(TEXT("Top-down review: no triangulated footprint for sector %d."), SectorIndex));
                continue;
            }
            ++FilledSectorCount;
            for (const FVector2D& Point : Footprint.Vertices)
            {
                Bounds += Point;
            }
        }
        if (!Bounds.bIsValid)
        {
            return false;
        }

        const FVector2D Center = Bounds.GetCenter();
        const FVector2D Size = Bounds.GetSize();
        const int32 Margin = FMath::Clamp(ImageSize / 20, 16, 128);
        const double Scale = double(ImageSize - 2 * Margin - 1) / FMath::Max(Size.X, Size.Y);
        const double PixelCenter = (ImageSize - 1) * 0.5;

        TArray<FColor> Pixels;
        Pixels.Init(FColor(248, 248, 248), ImageSize * ImageSize);
        int32 TriangleCount = 0;
        for (int32 SectorIndex = 0; SectorIndex < Footprints.Num(); ++SectorIndex)
        {
            FDoomWadSectorFootprint& Footprint = Footprints[SectorIndex];
            for (FVector2D& Point : Footprint.Vertices)
            {
                Point = FVector2D(PixelCenter + (Point.X - Center.X) * Scale,
                                  PixelCenter - (Point.Y - Center.Y) * Scale);
            }

            const FColor FillColor = MakeSectorColor(SectorIndex);
            for (int32 Index = 0; Index < Footprint.Triangles.Num(); Index += 3)
            {
                // The pixel Y axis points down. Swap B and C to keep a positive edge test.
                const FVector2D& A = Footprint.Vertices[Footprint.Triangles[Index]];
                const FVector2D& B = Footprint.Vertices[Footprint.Triangles[Index + 2]];
                const FVector2D& C = Footprint.Vertices[Footprint.Triangles[Index + 1]];
                const int32 MinX = FMath::Clamp(FMath::FloorToInt(FMath::Min3(A.X, B.X, C.X)), 0, ImageSize - 1);
                const int32 MinY = FMath::Clamp(FMath::FloorToInt(FMath::Min3(A.Y, B.Y, C.Y)), 0, ImageSize - 1);
                const int32 MaxX = FMath::Clamp(FMath::CeilToInt(FMath::Max3(A.X, B.X, C.X)), 0, ImageSize - 1);
                const int32 MaxY = FMath::Clamp(FMath::CeilToInt(FMath::Max3(A.Y, B.Y, C.Y)), 0, ImageSize - 1);
                for (int32 Y = MinY; Y <= MaxY; ++Y)
                {
                    for (int32 X = MinX; X <= MaxX; ++X)
                    {
                        const FVector2D P(double(X) + 0.5, double(Y) + 0.5);
                        if (FVector2D::CrossProduct(B - A, P - A) >= -UE_DOUBLE_SMALL_NUMBER
                            && FVector2D::CrossProduct(C - B, P - B) >= -UE_DOUBLE_SMALL_NUMBER
                            && FVector2D::CrossProduct(A - C, P - C) >= -UE_DOUBLE_SMALL_NUMBER)
                        {
                            Pixels[Y * ImageSize + X] = FillColor;
                        }
                    }
                }
                ++TriangleCount;
            }
        }

        for (const FDoomWadSectorFootprint& Footprint : Footprints)
        {
            for (const FIntPoint& Edge : Footprint.BoundaryEdges)
            {
                const FVector2D& A = Footprint.Vertices[Edge.X];
                const FVector2D& B = Footprint.Vertices[Edge.Y];
                DrawLine(Pixels, ImageSize, ImageSize,
                    FMath::RoundToInt(A.X), FMath::RoundToInt(A.Y),
                    FMath::RoundToInt(B.X), FMath::RoundToInt(B.Y), FColor(24, 24, 24));
            }
        }

        if (!WritePngToDisk(OutputPath, Pixels, ImageSize, ImageSize, Ar))
        {
            return false;
        }

        Ar.Log(*FString::Printf(
            TEXT("AA.ExportTopDownReview succeeded: sectorFilter=%d filledSectors=%d triangles=%d image=%dx%d out=%s"),
            SectorFilter, FilledSectorCount, TriangleCount, ImageSize, ImageSize,
            *FPaths::ConvertRelativePathToFull(OutputPath)));
        return true;
    }

    static bool ExportPerspectiveReviewImage(UWorld* World, const FString& WadPath, const FString& MapName,
        const FString& OutputPath, int32 ImageSize, FOutputDevice& Ar, int32 MotionSector = INDEX_NONE, float OpenCeiling = 0,
        bool bTextured = false, bool bRetryBlankOverview = true)
    {
        if (!World)
        {
            Ar.Log(TEXT("AA.ExportPerspectiveReview requires an active world."));
            return false;
        }
        if (ImageSize < 256 || ImageSize > 4096)
        {
            Ar.Log(TEXT("ImageSize must be between 256 and 4096."));
            return false;
        }
        if (!UDoomWadLoader::LoadDoomWadMap(WadPath, MapName))
        {
            Ar.Log(*FString::Printf(TEXT("AA.ExportPerspectiveReview failed to load map: %s (%s)"), *MapName, *WadPath));
            return false;
        }

        const bool bMotionReview = MotionSector != INDEX_NONE;
        const bool bScrollReview = bMotionReview && bTextured;
        FVector MotionFocus = FVector::ZeroVector;
        FVector MotionCamera = FVector::ZeroVector;
        double DoorDepth = 0.0;
        if (bMotionReview)
        {
            const FDoomWadMapData& Map = *UDoomWadLoader::GetLastWadMapData();
            if (!Map.Sectors.IsValidIndex(MotionSector)
                || Map.Sectors[MotionSector].FloorHeight != Map.Sectors[MotionSector].CeilingHeight
                || !FMath::IsFinite(OpenCeiling) || OpenCeiling <= Map.Sectors[MotionSector].CeilingHeight)
            {
                Ar.Log(TEXT("Motion review requires an initially closed sector and a higher open ceiling."));
                return false;
            }

            double Longest = 0.0;
            for (int32 Index = 0; Index < Map.Lines.Num(); ++Index)
            {
                const FWadLineDef& Raw = Map.Lines[Index];
                const int32 Front = Map.GetSectorForSide(Raw.Side[0]);
                const int32 Back = Map.GetSectorForSide(Raw.Side[1]);
                if (Front == INDEX_NONE || Back == INDEX_NONE || (Front == MotionSector) == (Back == MotionSector))
                {
                    continue;
                }
                FWadWallLine Line;
                if (!BuildWadWallLine(Map, Index, Line))
                {
                    continue;
                }
                const FVector2D Edge = Line.To - Line.From;
                const double Width = Edge.Size();
                if (Width <= Longest)
                {
                    continue;
                }
                Longest = Width;
                const double Direction = Front == MotionSector ? -1.0 : 1.0;
                const FVector TowardRoom(Edge.Y / Width * Direction, -Edge.X / Width * Direction, 0.0);
                const FVector2D Midpoint = (Line.From + Line.To) * 0.5;
                const double Z = (Map.Sectors[MotionSector].CeilingHeight + double(OpenCeiling)) * 0.5;
                MotionFocus = FVector(Midpoint.X, Midpoint.Y, Z);
                DoorDepth = FMath::Max(24.0, Width * 0.25);
                MotionCamera = MotionFocus + TowardRoom * DoorDepth;
                if (bScrollReview)
                {
                    MotionCamera.Z = Map.Sectors[MotionSector].FloorHeight + 46.0;
                    MotionFocus.Z = Map.Sectors[MotionSector].FloorHeight + 14.0;
                }
            }
            if (Longest == 0.0)
            {
                Ar.Log(TEXT("Motion review could not find a line shared with another sector."));
                return false;
            }
        }

        ASectorMeshBuilderActor* Builder = World->SpawnActor<ASectorMeshBuilderActor>(ASectorMeshBuilderActor::StaticClass(), FTransform::Identity);
        if (!Builder)
        {
            Ar.Log(TEXT("Failed to spawn SectorMeshBuilderActor."));
            return false;
        }
        Builder->SetBuildWallsEnabled(true);
        Builder->SetBuildFloorsEnabled(true);
        Builder->SetBuildCeilingsEnabled(bMotionReview);
        Builder->SetFloorVertexColor(FColor(184, 72, 72, 255));
        Builder->SetWallVertexColor(FColor(255, 236, 128, 255));
        Builder->BuildSectorsFromLastWad();

        UMaterialInterface* GeometryMaterial = bTextured ? nullptr : LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
        if (!bTextured && !GeometryMaterial)
        {
            Ar.Log(TEXT("Failed to load the geometry review material."));
            Builder->Destroy();
            return false;
        }

        TArray<UProceduralMeshComponent*> SolidReviewMeshes;
        TArray<UProceduralMeshComponent*> PaneReviewMeshes;
        const FName MotionSectorTag(*FString::Printf(TEXT("AA.Sector.%d"), MotionSector));
        const auto RefreshReviewMeshes = [&]()
        {
            SolidReviewMeshes.Reset();
            PaneReviewMeshes.Reset();
            TArray<UProceduralMeshComponent*> ReviewPMCs;
            Builder->GetComponents(ReviewPMCs);
            for (UProceduralMeshComponent* Mesh : ReviewPMCs)
            {
                if (!Mesh->IsVisible()
                    || (Mesh->ComponentHasTag(TEXT("AA.Sector.Ceiling")) && !Mesh->ComponentHasTag(MotionSectorTag)))
                {
                    continue;
                }
                const bool bPane = !bTextured && Mesh->ComponentHasTag(TEXT("AA.Wall.Translucent"));
                (bPane ? PaneReviewMeshes : SolidReviewMeshes).Add(Mesh);
                if (GeometryMaterial && !Mesh->ComponentHasTag(TEXT("AA.Wall.Masked")))
                {
                    for (int32 SectionIndex = 0; SectionIndex < Mesh->GetNumSections(); ++SectionIndex)
                    {
                        Mesh->SetMaterial(SectionIndex, GeometryMaterial);
                    }
                }
            }
        };
        RefreshReviewMeshes();
#if WITH_EDITOR
        FAssetCompilingManager::Get().FinishAllCompilation();
#endif

        const FBox Bounds = Builder->GetComponentsBoundingBox(true);
        if (!Bounds.IsValid)
        {
            Ar.Log(TEXT("Built mesh has invalid bounds."));
            Builder->Destroy();
            return false;
        }

        const FVector Center = Bounds.GetCenter();
        const FVector Extent = Bounds.GetExtent();
        const float RadiusXY = FMath::Max(FMath::Max(Extent.X, Extent.Y), 1.0f);
        const float Height = FMath::Max(Extent.Z, 64.0f);

        const FVector ViewDirection = FVector(-1.0f, -0.75f, 0.60f).GetSafeNormal();
        ASceneCapture2D* CaptureActor = World->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(), Center, FRotator::ZeroRotator);
        if (!CaptureActor)
        {
            Ar.Log(TEXT("Failed to spawn SceneCapture2D."));
            Builder->Destroy();
            return false;
        }

        USceneCaptureComponent2D* CaptureComponent = CaptureActor->GetCaptureComponent2D();
        UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>(CaptureActor);
        RenderTarget->RenderTargetFormat = RTF_RGBA32f;
        RenderTarget->ClearColor = FLinearColor::Black;
        const int32 TileImageSize = bMotionReview ? ImageSize : FMath::Max(ImageSize / 2, 256);
        RenderTarget->InitAutoFormat(TileImageSize, TileImageSize);
        RenderTarget->UpdateResourceImmediate(true);

        CaptureComponent->TextureTarget = RenderTarget;
        CaptureComponent->ProjectionType = ECameraProjectionMode::Perspective;
        CaptureComponent->FOVAngle = bScrollReview ? 100.0f : bMotionReview ? 132.0f : 42.0f;
        if (bTextured)
        {
            CaptureComponent->ShowFlags.SetEyeAdaptation(false);
        }
        CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        CaptureComponent->bCaptureEveryFrame = false;
        CaptureComponent->bCaptureOnMovement = false;

        const auto ShowMeshes = [CaptureComponent](const TArray<UProceduralMeshComponent*>& Meshes)
        {
            CaptureComponent->ClearShowOnlyComponents();
            for (UProceduralMeshComponent* Mesh : Meshes)
            {
                CaptureComponent->ShowOnlyComponent(Mesh);
            }
        };

        auto CaptureReviewPixels = [&](const FVector& FocusCenter, float FocusRadiusXY, TArray<FColor>& OutPixels) -> bool
        {
            const FVector CameraLocation = bMotionReview ? MotionCamera
                : FocusCenter + (ViewDirection * (FocusRadiusXY * 2.2f + Height * 0.65f)) + FVector(0.0f, 0.0f, Height * 0.75f);
            CaptureActor->SetActorLocation(CameraLocation);
            CaptureActor->SetActorRotation((FocusCenter - CameraLocation).Rotation());

            FTextureRenderTargetResource* Target = RenderTarget->GameThread_GetRenderTargetResource();
            if (!Target)
            {
                return false;
            }

            const auto CaptureBuffer = [&](ESceneCaptureSource Source, TArray<FLinearColor>& Buffer)
            {
                CaptureComponent->CaptureSource = Source;
                World->SendAllEndOfFrameUpdates();
                FlushRenderingCommands();
                CaptureComponent->CaptureScene();
                FlushRenderingCommands();
                return Target->ReadLinearColorPixels(Buffer) && Buffer.Num() == TileImageSize * TileImageSize;
            };
            if (bTextured)
            {
                ShowMeshes(SolidReviewMeshes);
                TArray<FLinearColor> Colors;
                if (!CaptureBuffer(ESceneCaptureSource::SCS_SceneColorHDRNoAlpha, Colors))
                {
                    return false;
                }
                OutPixels.SetNumUninitialized(Colors.Num());
                for (int32 Index = 0; Index < Colors.Num(); ++Index)
                {
                    Colors[Index].A = 1.0f;
                    OutPixels[Index] = Colors[Index].ToFColorSRGB();
                }
                return true;
            }

            // Use geometry buffers for the diagnostic colors independently of scene lights and materials.
            TArray<FLinearColor> Normals;
            TArray<FLinearColor> Depths;
            ShowMeshes(SolidReviewMeshes);
            if (!CaptureBuffer(ESceneCaptureSource::SCS_Normal, Normals)
                || !CaptureBuffer(ESceneCaptureSource::SCS_SceneDepth, Depths))
            {
                return false;
            }
            TArray<FLinearColor> PaneDepths;
            if (!PaneReviewMeshes.IsEmpty())
            {
                ShowMeshes(PaneReviewMeshes);
                if (!CaptureBuffer(ESceneCaptureSource::SCS_SceneDepth, PaneDepths))
                {
                    return false;
                }
            }

            const double MaxGeometryDepth = FVector::Distance(CameraLocation, Bounds.GetCenter()) + Extent.Size() + 1.0;
            const auto HasGeometryDepth = [MaxGeometryDepth](double Depth)
            {
                return Depth > 0.0 && Depth <= MaxGeometryDepth && FMath::IsFinite(Depth);
            };
            const FVector Light = FVector(-0.65, -0.45, 1.0).GetSafeNormal();
            OutPixels.SetNumUninitialized(Depths.Num());
            for (int32 Index = 0; Index < Depths.Num(); ++Index)
            {
                const double Depth = Depths[Index].R;
                FLinearColor Color(FColor(29, 34, 45));
                if (HasGeometryDepth(Depth))
                {
                    const FLinearColor& Sample = Normals[Index];
                    const FVector Normal = FVector(Sample.R, Sample.G, Sample.B).GetSafeNormal();
                    const bool bHorizontal = FMath::Abs(Normal.Z) > 0.7;
                    FLinearColor BaseColor = bHorizontal
                        ? FLinearColor(0.22f, 0.48f, 0.61f)
                        : FLinearColor(0.66f, 0.48f, 0.26f);
                    if (bMotionReview)
                    {
                        if (!bHorizontal && FMath::IsNearlyEqual(Depth, DoorDepth, 1.0))
                        {
                            BaseColor = FLinearColor(0.85f, 0.33f, 0.12f);
                        }
                        else if (Depth > DoorDepth + 1.0)
                        {
                            BaseColor *= 0.72f;
                        }
                    }
                    const float Shade = 0.45f + 0.55f * FMath::Abs(FVector::DotProduct(Normal, Light));
                    Color = BaseColor * Shade;
                }
                // Outline the panes in green while retaining the geometry visible behind them.
                if (PaneDepths.IsValidIndex(Index) && HasGeometryDepth(PaneDepths[Index].R)
                    && (!HasGeometryDepth(Depth) || PaneDepths[Index].R <= Depth))
                {
                    Color = FMath::Lerp(Color, FLinearColor(0.04f, 0.88f, 0.38f), 0.45f);
                }
                OutPixels[Index] = Color.ToFColorSRGB();
                OutPixels[Index].A = 255;
            }
            return true;
        };

        if (bScrollReview)
        {
            Builder->SetSectorCeilingZ(MotionSector, OpenCeiling);
            RefreshReviewMeshes();
            const TCHAR* FrameNames[] = {TEXT("before"), TEXT("after")};
            bool bSaved = true;
            for (int32 Frame = 0; Frame < UE_ARRAY_COUNT(FrameNames) && bSaved; ++Frame)
            {
                if (Frame == 1 && !Builder->SetSectorTextureScrollTexels(MotionSector, false, FVector2D(17.0, 11.0)))
                {
                    bSaved = false;
                    break;
                }
                TArray<FColor> Pixels;
                const FString Name = FString::Printf(TEXT("%s-%s.png"), *FPaths::GetBaseFilename(OutputPath), FrameNames[Frame]);
                const FString FramePath = FPaths::GetPath(OutputPath) / Name;
                bSaved = CaptureReviewPixels(MotionFocus, 0.0f, Pixels)
                    && WritePngToDisk(FramePath, Pixels, ImageSize, ImageSize, Ar);
                if (bSaved)
                {
                    Ar.Log(*FString::Printf(TEXT("AA.ExportTextureScrollReview saved %s: %s"), FrameNames[Frame], *FramePath));
                }
            }
            CaptureActor->Destroy();
            Builder->Destroy();
            return bSaved;
        }

        if (bMotionReview)
        {
            FVector2D Initial;
            bool bSaved = Builder->GetSectorSurfaceHeights(MotionSector, Initial);
            const TCHAR* StateNames[] = {TEXT("closed"), TEXT("partly-open"), TEXT("fully-open")};
            const double StateHeights[] = {Initial.Y, FMath::Lerp(Initial.Y, double(OpenCeiling), 0.45), OpenCeiling};
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(StateHeights) && bSaved; ++Index)
            {
                Builder->SetSectorCeilingZ(MotionSector, float(StateHeights[Index]));
                RefreshReviewMeshes();
                TArray<FColor> Pixels;
                const FString Filename = FString::Printf(TEXT("%s-%s.png"), *FPaths::GetBaseFilename(OutputPath), StateNames[Index]);
                const FString FramePath = FPaths::GetPath(OutputPath) / Filename;
                bSaved = CaptureReviewPixels(MotionFocus, 0.0f, Pixels)
                    && WritePngToDisk(FramePath, Pixels, ImageSize, ImageSize, Ar);
                if (bSaved)
                {
                    Ar.Log(*FString::Printf(TEXT("AA.ExportSectorMotionReview saved %s at ceiling Z %.2f: %s"),
                        StateNames[Index], StateHeights[Index], *FramePath));
                }
            }
            CaptureActor->Destroy();
            Builder->Destroy();
            return bSaved;
        }

        struct FReviewQuadrant
        {
            FString Label;
            FVector FocusCenter;
            float FocusRadiusXY = 0.0f;
            TArray<FColor> Pixels;
        };

        const float OffsetX = Extent.X * 0.42f;
        const float OffsetY = Extent.Y * 0.42f;
        const float FocusRadius = FMath::Max(FMath::Max(Extent.X, Extent.Y) * 0.58f, 256.0f);
        TArray<FReviewQuadrant> Quadrants;
        Quadrants.Reserve(4);
        Quadrants.Add({ TEXT("NW"), Center + FVector(-OffsetX,  OffsetY, 0.0f), FocusRadius });
        Quadrants.Add({ TEXT("NE"), Center + FVector( OffsetX,  OffsetY, 0.0f), FocusRadius });
        Quadrants.Add({ TEXT("SW"), Center + FVector(-OffsetX, -OffsetY, 0.0f), FocusRadius });
        Quadrants.Add({ TEXT("SE"), Center + FVector( OffsetX, -OffsetY, 0.0f), FocusRadius });

        for (FReviewQuadrant& Quadrant : Quadrants)
        {
            if (!CaptureReviewPixels(Quadrant.FocusCenter, Quadrant.FocusRadiusXY, Quadrant.Pixels))
            {
                Ar.Log(*FString::Printf(TEXT("Failed to capture perspective quadrant %s."), *Quadrant.Label));
                CaptureActor->Destroy();
                Builder->Destroy();
                return false;
            }
        }

        TArray<FColor> SheetPixels;
        SheetPixels.Init(FColor::Black, ImageSize * ImageSize);
        auto BlitTile = [&](const TArray<FColor>& TilePixels, int32 DestX, int32 DestY)
        {
            for (int32 Y = 0; Y < TileImageSize; ++Y)
            {
                for (int32 X = 0; X < TileImageSize; ++X)
                {
                    const int32 SheetX = DestX + X;
                    const int32 SheetY = DestY + Y;
                    if (SheetX < 0 || SheetY < 0 || SheetX >= ImageSize || SheetY >= ImageSize)
                    {
                        continue;
                    }
                    SheetPixels[(SheetY * ImageSize) + SheetX] = TilePixels[(Y * TileImageSize) + X];
                }
            }
        };

        if (Quadrants.Num() == 4)
        {
            BlitTile(Quadrants[0].Pixels, 0, 0);
            BlitTile(Quadrants[1].Pixels, TileImageSize, 0);
            BlitTile(Quadrants[2].Pixels, 0, TileImageSize);
            BlitTile(Quadrants[3].Pixels, TileImageSize, TileImageSize);
        }

        CaptureActor->Destroy();
        Builder->Destroy();

        // A fresh offscreen editor can return a blank first overview. Retry the capture once
        // with a new scene capture and builder before writing the image.
        if (bTextured && !Algo::AnyOf(SheetPixels, [](const FColor& Pixel)
            { return Pixel.R != 0 || Pixel.G != 0 || Pixel.B != 0; }))
        {
            if (bRetryBlankOverview)
            {
                Ar.Log(TEXT("Textured overview was blank. Retrying the capture."));
                return ExportPerspectiveReviewImage(World, WadPath, MapName, OutputPath, ImageSize, Ar,
                    INDEX_NONE, 0, true, false);
            }
            Ar.Log(TEXT("Textured overview was blank on both attempts."));
            return false;
        }

        const bool bSaved = WritePngToDisk(OutputPath, SheetPixels, ImageSize, ImageSize, Ar);
        if (bSaved)
        {
            Ar.Log(*FString::Printf(
                TEXT("AA.ExportPerspectiveReview succeeded: center=(%.1f,%.1f,%.1f) extent=(%.1f,%.1f,%.1f) tiles=%dx%d sheet=%dx%d out=%s"),
                Center.X, Center.Y, Center.Z,
                Extent.X, Extent.Y, Extent.Z,
                TileImageSize, TileImageSize,
                ImageSize, ImageSize,
                *FPaths::ConvertRelativePathToFull(OutputPath)));
        }

        return bSaved;
    }

    virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) override
    {
#if WITH_EDITOR
        if (FParse::Command(&Cmd, TEXT("AA.WADSURFACES")))
        {
            Ar.Log(OpenNativeWadSurfaceInspector() ? TEXT("Opened the WAD surface inspector.")
                : TEXT("AA.WadSurfaces requires the Unreal Editor."));
            return true;
        }
#endif
        if (FParse::Command(&Cmd, TEXT("AA.LOADWAD")))
        {
            FString WadPath = FParse::Token(Cmd, false);
            FString MapName = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.LoadWad <WadPathOrDir> <MapName>"));
                Ar.Log(TEXT("  Hint: If a directory is provided, the first .wad found will be used."));
                return true;
            }

            WadPath = ResolvePathOrProjectRelative(WadPath);

            // Allow passing a directory containing a WAD
            if (FPaths::DirectoryExists(WadPath))
            {
                FString Picked;
                if (!TryAutoPickWadFromDirectory(WadPath, Picked))
                {
                    Ar.Log(*FString::Printf(TEXT("No .wad files found under directory: %s"), *WadPath));
                    return true;
                }
                WadPath = Picked;
            }

            // Accept .map files if they are actual IWAD/PWAD containers
            if (FPaths::GetExtension(WadPath, true).Equals(TEXT(".map"), ESearchCase::IgnoreCase))
            {
                if (!LooksLikeWadFile(WadPath))
                {
                    Ar.Log(TEXT("AA.LoadWad expects a WAD (IWAD/PWAD). The provided .map is not a WAD container."));
                    Ar.Log(TEXT("Use: AA.LoadLegacyMap <PathToAAMap> for native A&A .MAP parsing."));
                    return true;
                }
                else
                {
                    Ar.Log(TEXT("Treating .map as WAD (IWAD/PWAD signature detected)."));
                }
            }

            if (!FPaths::FileExists(WadPath))
            {
                Ar.Log(*FString::Printf(TEXT("WAD file not found: %s"), *WadPath));
                return true; // handled
            }

            if (MapName.IsEmpty())
            {
                Ar.Log(TEXT("Missing <MapName>. Example: AA.LoadWad Content/TestData/doom2.wad MAP01"));
                return true;
            }

            MapName = SanitizeMapMarker(MapName);

            if (UDoomWadLoader::LoadDoomWadMap(WadPath, MapName))
            {
                Ar.Log(*FString::Printf(TEXT("AA.LoadWad succeeded: %s (%s)"), *MapName, *WadPath));
            }
            else
            {
                Ar.Log(*FString::Printf(TEXT("AA.LoadWad failed: %s (%s)"), *MapName, *WadPath));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.LOADLEGACYMAP")))
        {
            FString MapPath = FParse::Token(Cmd, false);
            if (MapPath.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.LoadLegacyMap <PathToAAMap>"));
                return true;
            }
            MapPath = ResolvePathOrProjectRelative(MapPath);
            if (!FPaths::FileExists(MapPath))
            {
                Ar.Log(*FString::Printf(TEXT("Legacy map file not found: %s"), *MapPath));
                return true;
            }
            if (ULegacyMapLoader::LoadLegacyMapFromPath(MapPath))
            {
                const auto Stats = ULegacyMapLoader::GetLastLegacyStats();
                Ar.Log(*FString::Printf(TEXT("AA.LoadLegacyMap succeeded: V=%d L=%d Sides=%d Sec=%d (%s)"), Stats.NumVertices, Stats.NumLines, Stats.NumSides, Stats.NumSectors, *MapPath));
            }
            else
            {
                Ar.Log(*FString::Printf(TEXT("AA.LoadLegacyMap failed: %s"), *MapPath));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTMAPJSON")))
        {
            const FString Input = FParse::Token(Cmd, false);
            const FString Output = FParse::Token(Cmd, false);
            const FString Marker = FParse::Token(Cmd, false);
            if (Input.IsEmpty() || Output.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.ExportMapJson <MapOrWadPath> <OutputJson> [MapMarker]"));
                return true;
            }

            const FString InputPath = ResolvePathOrProjectRelative(Input);
            const FString OutputPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Output);
            const FString MapName = Marker.IsEmpty() ? FPaths::GetBaseFilename(InputPath) : Marker;
            if (UDoomWadLoader::ExportDoomWadMapJson(InputPath, MapName, OutputPath))
            {
                Ar.Log(*FString::Printf(TEXT("AA.ExportMapJson succeeded: %s"), *OutputPath));
            }
            else
            {
                Ar.Log(*FString::Printf(TEXT("AA.ExportMapJson failed: %s"), *InputPath));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTTOPDOWNREVIEW")))
        {
            FString WadPath = FParse::Token(Cmd, false);
            FString MapName = FParse::Token(Cmd, false);
            FString OutputPath = FParse::Token(Cmd, false);
            FString SizeToken = FParse::Token(Cmd, false);
            const FString SectorToken = FParse::Token(Cmd, false);

            if (WadPath.IsEmpty() || MapName.IsEmpty() || OutputPath.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.ExportTopDownReview <WadPath> <MapName> <OutputPng> [ImageSize] [SectorId]"));
                return true;
            }

            WadPath = ResolvePathOrProjectRelative(WadPath);
            OutputPath = ResolvePathOrProjectRelative(OutputPath);
            MapName = SanitizeMapMarker(MapName);

            if (!FPaths::FileExists(WadPath))
            {
                Ar.Log(*FString::Printf(TEXT("WAD file not found: %s"), *WadPath));
                return true;
            }

            const int32 ImageSize = SizeToken.IsEmpty() ? 2048 : FMath::Max(256, FCString::Atoi(*SizeToken));
            int32 SectorFilter = INDEX_NONE;
            if (!SectorToken.IsEmpty() && (!LexTryParseString(SectorFilter, *SectorToken) || SectorFilter < 0))
            {
                Ar.Log(TEXT("SectorId must be a nonnegative integer."));
                return true;
            }
            if (!UDoomWadLoader::LoadDoomWadMap(WadPath, MapName))
            {
                Ar.Log(*FString::Printf(TEXT("AA.ExportTopDownReview failed to load map: %s (%s)"), *MapName, *WadPath));
                return true;
            }

            if (!ExportTopDownReviewImage(OutputPath, ImageSize, SectorFilter, Ar))
            {
                Ar.Log(TEXT("AA.ExportTopDownReview failed during image export."));
                return true;
            }

            return true;
        }
        else if (const bool bTextureScrollReview = FParse::Command(&Cmd, TEXT("AA.EXPORTTEXTURESCROLLREVIEW"));
            bTextureScrollReview || FParse::Command(&Cmd, TEXT("AA.EXPORTSECTORMOTIONREVIEW")))
        {
            const FString MapPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Output = FParse::Token(Cmd, false);
            const FString SectorToken = FParse::Token(Cmd, false);
            const FString HeightToken = FParse::Token(Cmd, false);
            const FString SizeToken = FParse::Token(Cmd, false);
            int32 SectorIndex = INDEX_NONE;
            float OpenCeiling = 0;
            if (MapPath.IsEmpty() || MapName.IsEmpty() || Output.IsEmpty()
                || !LexTryParseString(SectorIndex, *SectorToken) || SectorIndex < 0
                || !LexTryParseString(OpenCeiling, *HeightToken))
            {
                Ar.Log(*FString::Printf(TEXT("Usage: %s <MapPath> <MapName> <OutputPng> <SectorId> <OpenCeilingZ> [ImageSize]"),
                    bTextureScrollReview ? TEXT("AA.ExportTextureScrollReview") : TEXT("AA.ExportSectorMotionReview")));
                return true;
            }
            const int32 ImageSize = SizeToken.IsEmpty() ? 750 : FCString::Atoi(*SizeToken);
            const FString OutputPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Output);
            if (!ExportPerspectiveReviewImage(InWorld, MapPath, MapName, OutputPath, ImageSize, Ar, SectorIndex, OpenCeiling, bTextureScrollReview))
            {
                Ar.Log(bTextureScrollReview ? TEXT("AA.ExportTextureScrollReview failed.") : TEXT("AA.ExportSectorMotionReview failed."));
            }
            return true;
        }
#if WITH_EDITOR
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADCOLORFLASH")))
        {
            if (!RefreshNativeWadColorFlash(Ar)) { UE_LOG(LogTemp,Error,TEXT("AA.RefreshWadColorFlash failed.")); }
            UE_LOG(LogTemp,Display,TEXT("ColorFlash metadata refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADCHARACTERFRONTEND")))
        {
            if (!RefreshNativeWadCharacterFrontend(Ar)) { UE_LOG(LogTemp, Error, TEXT("AA.RefreshWadCharacterFrontend failed.")); }
            UE_LOG(LogTemp, Display, TEXT("Character frontend refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.CREATECLASSICWADHUD")))
        {
            if (!SaveNativeWadHud(Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.CreateClassicWadHUD failed."));
            }
            UE_LOG(LogTemp, Display, TEXT("Classic WAD HUD import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.CREATENATIVEWADTOWN")))
        {
            if (!SaveNativeWadTown(Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.CreateNativeWadTown failed."));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD town import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.IMPORTNATIVEWAD")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.ImportNativeWad <WadPath> <MapName> </Game/MapPackage>"));
                return true;
            }
            if (!UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !SaveNativeWadLevel(Package, WadPath, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ImportNativeWad failed for %s."), *Package);
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.IMPORTWADDOORS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const bool bSaved = !WadPath.IsEmpty() && !MapName.IsEmpty() && UDoomWadLoader::LoadDoomWadMap(WadPath, MapName)
                && SaveNativeWadDoors(InWorld, Ar);
            if (!bSaved)
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ImportWadDoors failed. Usage: AA.ImportWadDoors <WadPath> <MapName>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD door import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.IMPORTNATIVEWADITEMS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !SaveNativeWadItems(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ImportNativeWadItems failed for %s."), *Package);
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD item import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADITEMRULES")))
        {
            if (!SaveNativeWadItemRules(Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshWadItemRules failed."));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD item rules refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.IMPORTWADGAMEPLAY")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Mode = FParse::Token(Cmd, false);
            const bool bPickupsOnly = Mode.Equals(TEXT("Pickups"), ESearchCase::IgnoreCase);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || (!Mode.IsEmpty() && !bPickupsOnly)
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !SaveNativeWadGameplay(InWorld, WadPath, Ar, bPickupsOnly))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ImportWadGameplay failed. Usage: AA.ImportWadGameplay <WadPath> <MapName> [Pickups]"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD gameplay import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.IMPORTWADNIGHTVISION")))
        {
            if (!SaveNativeWadNightVision(Ar)) { UE_LOG(LogTemp, Error, TEXT("AA.ImportWadNightVision failed.")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD NightVision material import finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSURFACES")))
        {
            const FString Package = FParse::Token(Cmd, false);
            if (!RefreshNativeWadSurfaces(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadSurfaces failed for %s."), *Package);
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD surface refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSHIELDINITIALFRAME")))
        {
            const FString Package = FParse::Token(Cmd, false);
            const FString Mode = FParse::Token(Cmd, false);
            const bool bAudit = Mode.Equals(TEXT("audit"),ESearchCase::IgnoreCase);
            if (Package.IsEmpty() || (!Mode.IsEmpty() && !bAudit)
                || !RefreshNativeWadShieldInitialFrame(Package,!bAudit,Ar))
            { UE_LOG(LogTemp,Error,TEXT("AA.RefreshNativeWadShieldInitialFrame failed. Usage: /Game/Maps/<Map> [audit]")); }
            UE_LOG(LogTemp,Display,TEXT("Native WAD shield frame refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADL41SCRIPTMISSILES")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName != TEXT("L41") || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadL41ScriptMissiles(Package, Ar))
            { UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadL41ScriptMissiles failed. Usage: <MAP> L41 /Game/Maps/L41")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD L41 script missiles refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADPACKEDENCOUNTERFAMILIES")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadPackedEncounterFamilies(Package, Ar))
            { UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadPackedEncounterFamilies failed. Usage: <MAP> <MapName> /Game/Maps/<Map>")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD packed encounter families refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADPACKEDDRUIDS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || (MapName != TEXT("L31") && MapName != TEXT("L22")) || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadPackedDruids(Package, Ar))
            { UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadPackedDruids failed. Usage: <MAP> <L31|L22> /Game/Maps/<Map>")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD packed Druids refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.CREATENATIVEWADSOURCELIGHTINGCANDIDATE")))
        {
            const FString WadPath=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString MapName=SanitizeMapMarker(FParse::Token(Cmd,false));
            const FString Source=FParse::Token(Cmd,false),Candidate=FParse::Token(Cmd,false);
            if(WadPath.IsEmpty()||MapName.IsEmpty()||Source.IsEmpty()||Candidate.IsEmpty()
                ||!UDoomWadLoader::LoadDoomWadMap(WadPath,MapName)||!CreateNativeWadSourceLightingCandidate(Source,Candidate,WadPath,Ar))
            {UE_LOG(LogTemp,Error,TEXT("AA.CreateNativeWadSourceLightingCandidate failed: <original.MAP> <MapName> <SourcePackage> <NEW CandidatePackage>"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD source lighting candidate creation finished"));return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.PREFLIGHTNATIVEWADSOURCELIGHTING")))
        {
            const FString WadPath=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString MapName=SanitizeMapMarker(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            if(WadPath.IsEmpty()||MapName.IsEmpty()||Package.IsEmpty()
                ||!UDoomWadLoader::LoadDoomWadMap(WadPath,MapName)||!RefreshNativeWadSourceLighting(Package,WadPath,Ar,true))
            {UE_LOG(LogTemp,Error,TEXT("AA.PreflightNativeWadSourceLighting failed. Usage: <MAP> <MapName> </Game/Maps/MapName>"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD source lighting metadata preflight finished"));return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSOURCELIGHTING")))
        {
            const FString WadPath=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString MapName=SanitizeMapMarker(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            if(WadPath.IsEmpty()||MapName.IsEmpty()||Package.IsEmpty()
                ||!UDoomWadLoader::LoadDoomWadMap(WadPath,MapName)||!RefreshNativeWadSourceLighting(Package,WadPath,Ar))
            {UE_LOG(LogTemp,Error,TEXT("AA.RefreshNativeWadSourceLighting failed. Usage: <MAP> <MapName> </Game/Maps/MapName>"));}
            UE_LOG(LogTemp,Display,TEXT("Native WAD source lighting metadata refresh finished"));return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADORDINARYSCENERY")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadOrdinaryScenery(Package, WadPath, Ar))
            { UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadOrdinaryScenery failed. Usage: <MAP> <MapName> </Game/Maps/Map>")); }
            UE_LOG(LogTemp, Display, TEXT("Native WAD ordinary scenery refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSKELETONKNIGHTS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadSkeletonKnights(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadSkeletonKnights failed. Usage: AA.RefreshNativeWadSkeletonKnights <WadPath> <MapName> </Game/MapPackage>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD Skeleton Knight refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADL151ENCOUNTERS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadL151Encounters(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadL151Encounters failed. Usage: AA.RefreshNativeWadL151Encounters <L151.MAP> <MapName> </Game/Maps/L151>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD L151 encounter refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADAMBIENTAUDIO")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadAmbientAudio(Package, WadPath, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadAmbientAudio failed. Usage: AA.RefreshNativeWadAmbientAudio <WadPath> <MapName> <MapPackage>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD ambient audio refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADACIDENVIRONMENT")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName != TEXT("L75") || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadAcidEnvironment(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadAcidEnvironment failed. Usage: AA.RefreshNativeWadAcidEnvironment <WadPath> L75 </Game/Maps/L75>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD acid environment refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.VERIFYNATIVEWADARRIVALRULES")))
        {
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false),Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!UDoomWadLoader::LoadDoomWadMap(Wad,FPaths::GetBaseFilename(Wad))||!VerifyNativeWadArrivalRules(Package,Report,Ar))
            {UE_LOG(LogTemp,Error,TEXT("Saved arrival rules verification failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADDAYNIGHT")))
        {
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            if(!UDoomWadLoader::LoadDoomWadMap(Wad,FPaths::GetBaseFilename(Wad))||!RefreshNativeWadDayNightCreatures(Package,Wad,Ar)){UE_LOG(LogTemp,Error,TEXT("Day/night metadata refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSTOREDDOORUNLOCK")))
        {
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            if(!UDoomWadLoader::LoadDoomWadMap(Wad,TEXT("L44"))||!RefreshNativeWadStoredDoorUnlock(Package,Ar)){UE_LOG(LogTemp,Error,TEXT("Stored DoorUnlock refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADSPRITELIGHTING")))
        {
            const FString Package=FParse::Token(Cmd,false);
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!NativeWadSpriteLighting::Refresh(Package,Report,Ar)){UE_LOG(LogTemp,Error,TEXT("World sprite lighting refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.PREPARENATIVEWADSOURCELOOKUP")))
        {
            const FString Package=FParse::Token(Cmd,false);
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!NativeWadSpriteLighting::PrepareLookup(Package,Wad,Report,Ar))
            {UE_LOG(LogTemp,Error,TEXT("Cooked source lookup preparation failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.PROMOTENATIVEWADSOURCELIGHTING")))
        {
            const FString Package=FParse::Token(Cmd,false);
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!NativeWadSpriteLighting::Promote(Package,Wad,Report,Ar)){UE_LOG(LogTemp,Error,TEXT("Source lighting promotion failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.VERIFYNATIVEMUSICTRANSPORT")))
        {
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!ReviewNativeWadMusicTransport(Report,Ar)){UE_LOG(LogTemp,Error,TEXT("Native music transport review failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.VERIFYRENDEREDMUSICPCM")))
        {
            const FString Asset=FParse::Token(Cmd,false);
            const FString Source=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!VerifyNativeRenderedMusicPCM(Asset,Source,Report,Ar)){UE_LOG(LogTemp,Error,TEXT("Rendered source-bank music PCM verification failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.VERIFYORIGINALMUSICPCM")))
        {
            const FString Asset=FParse::Token(Cmd,false);
            const FString Source=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!VerifyNativeOriginalMusicPCM(Asset,Source,Report,Ar)){UE_LOG(LogTemp,Error,TEXT("Original music stored PCM verification failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADOBJECTMETADATA")))
        {
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const bool Apply=FParse::Token(Cmd,false).Equals(TEXT("Apply"),ESearchCase::IgnoreCase);
            if(!NativeWadSpriteLighting::RefreshObjectMetadata(Report,Apply,Ar)){UE_LOG(LogTemp,Error,TEXT("Shared object metadata refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADWEAPONAUDIO")))
        {
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const bool Apply=FParse::Token(Cmd,false).Equals(TEXT("Apply"),ESearchCase::IgnoreCase);
            if(!NativeWadWeaponAudio::RefreshCatalog(Report,Apply,Ar)){UE_LOG(LogTemp,Error,TEXT("Bounded weapon audio refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVERESERVEDPALETTE")))
        {
            const FString Package=FParse::Token(Cmd,false);
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const bool Apply=FParse::Token(Cmd,false).Equals(TEXT("Apply"),ESearchCase::IgnoreCase);
            if(!NativeWadReservedPalette::Refresh(Package,Report,Apply,Ar))
            {UE_LOG(LogTemp,Error,TEXT("Bounded reserved palette refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADCROSSBOWDING")))
        {
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const bool Apply=FParse::Token(Cmd,false).Equals(TEXT("Apply"),ESearchCase::IgnoreCase);
            if(!NativeWadItemFeedback::RefreshCrossbowDing(Report,Apply,Ar)){UE_LOG(LogTemp,Error,TEXT("Bounded original crossbow refusal sound refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHWADCONTROLSART")))
        {
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const bool Apply=FParse::Token(Cmd,false).Equals(TEXT("Apply"),ESearchCase::IgnoreCase);
            if(!RefreshNativeWadControlsArt(Report,Apply,Ar)){UE_LOG(LogTemp,Error,TEXT("Bounded classic controls art refresh failed"));}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADTRANSLUCENTEFFECTS")))
        {
            const FString Wad=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString Map=SanitizeMapMarker(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            const FString Report=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            if(!UDoomWadLoader::LoadDoomWadMap(Wad,Map)||!RefreshNativeWadTranslucentEffects(Package,Wad,Report,Ar))
            {UE_LOG(LogTemp,Error,TEXT("Source effect presentation refresh failed: %s"),*Map);}
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADMAPBEHAVIORS")))
        {
            const FString WadPath=ResolvePathOrProjectRelative(FParse::Token(Cmd,false));
            const FString MapName=SanitizeMapMarker(FParse::Token(Cmd,false));
            const FString Package=FParse::Token(Cmd,false);
            if(!UDoomWadLoader::LoadDoomWadMap(WadPath,MapName)||!RefreshNativeWadMapBehaviors(Package,WadPath,Ar))
            { UE_LOG(LogTemp,Error,TEXT("Map behavior refresh failed: %s"),*MapName); }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADTERRAINFRICTION")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadTerrainFriction(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadTerrainFriction failed. Usage: AA.RefreshNativeWadTerrainFriction <WadPath> <MapName> </Game/MapPackage>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD terrain friction refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADPICKUPMETADATA")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadPickupMetadata(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadPickupMetadata failed. Usage: AA.RefreshNativeWadPickupMetadata <WadPath> <MapName> </Game/MapPackage>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD pickup metadata refresh finished"));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.REFRESHNATIVEWADMISSINGMATERIALS")))
        {
            const FString WadPath = ResolvePathOrProjectRelative(FParse::Token(Cmd, false));
            const FString MapName = SanitizeMapMarker(FParse::Token(Cmd, false));
            const FString Package = FParse::Token(Cmd, false);
            if (WadPath.IsEmpty() || MapName.IsEmpty() || Package.IsEmpty()
                || !UDoomWadLoader::LoadDoomWadMap(WadPath, MapName) || !RefreshNativeWadMissingMaterials(Package, Ar))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.RefreshNativeWadMissingMaterials failed. Usage: AA.RefreshNativeWadMissingMaterials <WadPath> <MapName> </Game/MapPackage>"));
            }
            UE_LOG(LogTemp, Display, TEXT("Native WAD missing material refresh finished"));
            return true;
        }
#endif
        else if (FParse::Command(&Cmd, TEXT("AA.USEWADDOOR")))
        {
            const FString SectorToken = FParse::Token(Cmd, false);
            int32 Sector = INDEX_NONE;
            if (InWorld && InWorld->IsGameWorld() && LexTryParseString(Sector, *SectorToken) && Sector >= 0)
            {
                for (TActorIterator<ANativeWadLevel> Actor(InWorld); Actor; ++Actor)
                {
                    if (Actor->UseDoor(Sector))
                    {
                        Ar.Logf(TEXT("Activated WAD door sector %d."), Sector);
                        return true;
                    }
                }
            }
            Ar.Log(TEXT("AA.UseWadDoor <Sector> needs an unlocked native door in a running game."));
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTNATIVEL30REVIEW")))
        {
            const FString Output = FParse::Token(Cmd, false);
            const FString SizeToken = FParse::Token(Cmd, false);
            const int32 ImageSize = SizeToken.IsEmpty() ? 900 : FCString::Atoi(*SizeToken);
            if (Output.IsEmpty() || !StartNativeL30Review(InWorld, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Output), ImageSize))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ExportNativeL30Review requires the saved L30 level and <OutputPng> [ImageSize]."));
                UE_LOG(LogTemp, Display, TEXT("Native L30 review finished"));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTNATIVEL30DOORREVIEW")))
        {
            const FString Output = FParse::Token(Cmd, false);
            const FString SizeToken = FParse::Token(Cmd, false);
            const int32 ImageSize = SizeToken.IsEmpty() ? 750 : FCString::Atoi(*SizeToken);
            if (Output.IsEmpty() || !StartNativeL30DoorReview(InWorld, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Output), ImageSize))
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ExportNativeL30DoorReview requires a running saved L30 and <OutputPng> [ImageSize]."));
                UE_LOG(LogTemp, Display, TEXT("Native L30 door review finished"));
            }
            return true;
        }
        else if (const bool bLighting = FParse::Command(&Cmd, TEXT("AA.EXPORTNATIVEWADLIGHTINGREVIEW"));
            bLighting || FParse::Command(&Cmd, TEXT("AA.EXPORTNATIVEL30PLAYERREVIEW")))
        {
            const FString File = FParse::Token(Cmd, false);
            const FString Size = FParse::Token(Cmd, false);
            const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), File);
            const int32 ImageSize = Size.IsEmpty() ? 720 : FCString::Atoi(*Size);
            const bool bStarted = !File.IsEmpty() && (bLighting ? StartNativeWadLightingReview(InWorld, Output, ImageSize)
                : StartNativeL30PlayerReview(InWorld, Output, ImageSize));
            if (!bStarted)
            {
                UE_LOG(LogTemp, Error, TEXT("The native review could not start on the opened game level."));
                UE_LOG(LogTemp, Display, TEXT("%s"), bLighting ? TEXT("Native WAD lighting review finished") : TEXT("Native L30 player review finished"));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTNATIVEWADPORTREVIEW")))
        {
            const FString Review = FParse::Token(Cmd, false).ToLower();
            const FString File = FParse::Token(Cmd, false);
            const FString Size = FParse::Token(Cmd, false);
            const FString Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), File);
            const int32 ImageSize = Size.IsEmpty() ? 720 : FCString::Atoi(*Size);
            bool bStarted = false;
            if (!File.IsEmpty())
            {
                if (Review == TEXT("sky"))
                {
                    bStarted = StartNativeWadLightingReview(InWorld, Output, ImageSize, true);
                }
                else if (Review == TEXT("river") || Review == TEXT("riverreload"))
                {
                    bStarted = StartNativeWadRiverReview(InWorld, Output, ImageSize, Review == TEXT("riverreload"));
                }
                else if (Review == TEXT("sourcelightingb") || Review == TEXT("sourcelightingbreload"))
                {
                    bStarted=StartNativeWadSourceLightingReview(InWorld,Output,ImageSize,Review==TEXT("sourcelightingbreload"));
                }
                else if (Review == TEXT("colorflash"))
                {
                    extern bool StartNativeWadColorFlashReview(UWorld*,const FString&);
                    bStarted = StartNativeWadColorFlashReview(InWorld,Output);
                }
                else if (Review == TEXT("nightvision"))
                {
                    bStarted = StartNativeWadNightVisionReview(InWorld, Output, ImageSize);
                }
                else if (Review == TEXT("scriptareaaudio"))
                {
                    extern bool StartNativeWadScriptAudioReview(UWorld*,const FString&);
                    bStarted=StartNativeWadScriptAudioReview(InWorld,Output);
                }
                else if(Review==TEXT("l22finish")||Review==TEXT("l22finishreload"))
                {
                    extern bool StartNativeWadL22FinishReview(UWorld*,const FString&,bool);
                    const bool Reload=Review==TEXT("l22finishreload");
                    bStarted=StartNativeWadL22FinishReview(InWorld,Output,Reload);
                    if(bStarted&&!Reload){bStarted=StartNativeWadExtensionReview(InWorld,Output,ImageSize,TEXT("namedquestl22finish"));}
                }
                else if(Review==TEXT("integratedpreparation")||Review==TEXT("integratedpreparationreload"))
                {
                    extern bool StartNativeWadIntegratedPreparationReview(UWorld*,const FString&,bool);
                    const bool Reload=Review==TEXT("integratedpreparationreload");
                    bStarted=StartNativeWadIntegratedPreparationReview(InWorld,Output,Reload);
                    if(bStarted&&!Reload){bStarted=StartNativeWadExtensionReview(InWorld,Output,ImageSize,TEXT("integratedpreparation"));}
                }
                else if(Review==TEXT("campaignpolicybank")||Review==TEXT("campaignpolicybuy"))
                {
                    extern bool StartNativeWadCampaignPolicyReview(UWorld*,const FString&,bool);
                    bStarted=StartNativeWadCampaignPolicyReview(InWorld,Output,Review==TEXT("campaignpolicybank"));
                }
                else if (Review==TEXT("preparationjourney"))
                {
                    extern bool StartNativeWadPreparationJourney(UWorld*,const FString&);
                    bStarted=StartNativeWadPreparationJourney(InWorld,Output);
                }
                else if (Review==TEXT("preparationprobe")||Review==TEXT("preparationcomplete")||Review==TEXT("preparationreload"))
                {
                    extern bool StartNativeWadQuestReplayCommerceReview(UWorld*,const FString&,const FString&);
                    bStarted=StartNativeWadQuestReplayCommerceReview(InWorld,Output,Review);
                }
                else if (Review==TEXT("questreplayjourney"))
                {
                    extern bool StartNativeWadQuestReplayJourney(UWorld*,const FString&);
                    bStarted=StartNativeWadQuestReplayJourney(InWorld,Output);
                }
                else if (Review==TEXT("questreplayshop")||Review==TEXT("questreplayreload"))
                {
                    extern bool StartNativeWadQuestReplayCommerceReview(UWorld*,const FString&,const FString&);
                    bStarted=StartNativeWadQuestReplayCommerceReview(InWorld,Output,Review);
                }
                else if (Review.StartsWith(TEXT("questrecovery")))
                {
                    extern bool StartNativeWadQuestRecoveryReview(UWorld*,const FString&,const FString&);
                    bStarted=StartNativeWadQuestRecoveryReview(InWorld,Output,Review);
                }
                else if (Review==TEXT("questabort"))
                {
                    extern bool StartNativeWadQuestAbortReview(UWorld*);
                    bStarted=StartNativeWadQuestAbortReview(InWorld);
                }
                else if (Review==TEXT("wandimpacts"))
                {
                    bStarted=StartNativeWadImpactReview(InWorld,Output,ImageSize);
                }
                else if(Review==TEXT("visualsurface"))
                {bStarted=StartNativeWadVisualSurfaceReview(InWorld,Output,ImageSize);}
                else if(Review==TEXT("transitionmemory"))
                {bStarted=StartNativeWadTransitionMemoryReview(InWorld,Output);}
                else if (Review==TEXT("reservedpalette"))
                {
                    bStarted=StartNativeWadReservedPaletteReview(InWorld,Output);
                }
                else if (Review==TEXT("loop13campaign")||Review==TEXT("loop13reload"))
                {
                    extern bool StartNativeWadCampaignVerification(UWorld*,const FString&,const FString&);
                    if(Review==TEXT("loop13reload"))
                    {bStarted=StartNativeWadCampaignVerification(InWorld,Output,TEXT("reload"));}
                    else
                    {
                        bStarted=StartNativeWadCampaignVerification(InWorld,Output,TEXT("observe"));
                        if(bStarted){bStarted=StartNativeWadExtensionReview(InWorld,Output,ImageSize,TEXT("namedcampaignchain"));}
                    }
                }
                else if (Review==TEXT("loop12survey")||Review==TEXT("loop12defeat")||Review==TEXT("loop12recover")||Review==TEXT("loop12recoveredreload"))
                {
                    extern bool StartNativeWadRecoveryReview(UWorld*,const FString&,const FString&);
                    bStarted=StartNativeWadRecoveryReview(InWorld,Output,Review);
                }
                else if (Review == TEXT("loop11presentation"))
                {
                    bStarted=StartNativeWadPresentationReview(InWorld,Output);
                }
                else if (Review.StartsWith(TEXT("loop10")))
                {
                    bStarted=StartNativeWadTownLoopReview(InWorld,Output,Review);
                }
                else if(Review==TEXT("parityl12reload"))
                {bStarted=StartNativeWadQuestReturnReview(InWorld,Output);}
                else if(Review==TEXT("spriteshading"))
                {bStarted=StartNativeWadSpriteLightingReview(InWorld,Output,ImageSize);}
                else if(Review==TEXT("controls"))
                {bStarted=StartNativeWadControlsReview(InWorld,Output);}
                else if(Review==TEXT("effecttranslucency")||Review==TEXT("effecttranslucencyreload"))
                {bStarted=StartNativeWadTranslucentEffectReview(InWorld,Output,ImageSize,Review==TEXT("effecttranslucencyreload"));}
                else if(Review==TEXT("savepolicy")||Review==TEXT("savepolicyreload"))
                {bStarted=StartNativeWadSavePolicyReview(InWorld,Output,Review==TEXT("savepolicyreload"));}
                else if(Review==TEXT("sourcepicking"))
                {bStarted=StartNativeWadSourcePickingReview(InWorld,Output);}
                else if(Review==TEXT("paritythrowcollect")||Review==TEXT("paritythrowcollectreload"))
                {bStarted=StartNativeWadThrowCollectReview(InWorld,Output,Review==TEXT("paritythrowcollectreload"));}
                else if(Review==TEXT("paritythrow")||Review==TEXT("paritythrowreload"))
                {bStarted=StartNativeWadThrowReview(InWorld,Output,Review==TEXT("paritythrowreload"));}
                else if (Review==TEXT("parityui")||Review==TEXT("parityuireload"))
                { bStarted=StartNativeWadParityUIReview(InWorld,Output,Review==TEXT("parityuireload")); }
                else if (Review.StartsWith(TEXT("equipmentmapping")) || Review.StartsWith(TEXT("equipmenttraction")))
                {
                    bStarted = StartNativeWadEquipmentJourneyReview(InWorld, Output, Review);
                }
                else if (Review == TEXT("magicmap") || Review == TEXT("magicmapreload"))
                {
                    bStarted = StartNativeWadMagicMapReview(InWorld, Output, Review == TEXT("magicmapreload"));
                }
                else if (Review == TEXT("ravine") || Review == TEXT("ambient") || Review == TEXT("l31tol22")
                    || Review == TEXT("l22trap") || Review == TEXT("liftsave") || Review == TEXT("liftreload")
                    || Review == TEXT("doorreload") || Review == TEXT("towntour") || Review == TEXT("townfailure")
                    || Review == TEXT("townreload") || Review == TEXT("townstart") || Review == TEXT("townscroll")
                    || Review == TEXT("townservices") || Review == TEXT("townservicesreload") || Review == TEXT("townservicesloadout")
                    || Review == TEXT("freshcampaign") || Review == TEXT("freshcampaignchain")
                    || Review == TEXT("inventory") || Review == TEXT("inventoryreload")
                    || Review == TEXT("itemuse") || Review == TEXT("itemusereload")
                    || Review == TEXT("economywater") || Review == TEXT("economywaterreload")
                    || Review == TEXT("rangedandtimed") || Review == TEXT("timeditemreload") || Review == TEXT("wandcombat")
                    || Review == TEXT("wandfireball")
                    || (Review == TEXT("boulderrail") || Review == TEXT("boulderrail75")) || Review == TEXT("specialammo") || Review == TEXT("specialammoreload")
                    || Review == TEXT("scriptdoorlockreload")
                    || Review == TEXT("finalcampaignreload")
                    || Review == TEXT("poisoncures") || Review == TEXT("poisoncuresreload") || Review == TEXT("poisoncurescompletereload")
                    || Review == TEXT("notes") || Review == TEXT("notesreload")
                    || Review == TEXT("options") || Review == TEXT("optionsreload")
                    || Review == TEXT("inventorygrid") || Review == TEXT("inventorygridreload")
                    || Review == TEXT("retainedhand") || Review == TEXT("retainedhandreload")
                    || Review == TEXT("journalpickup") || Review == TEXT("journalpickupreload")
                    || Review == TEXT("wardzero") || Review == TEXT("wardzeroreload") || Review == TEXT("wardexpiredzeroreload")
                    || Review == TEXT("itemowners") || Review == TEXT("itemownersreload") || Review == TEXT("itemownerscompletereload")
                    || Review == TEXT("wornjewelry") || Review == TEXT("wornjewelryreload")
                    || Review == TEXT("creaturelook")
                    || Review == TEXT("doormagic") || Review == TEXT("doormagicreload") || Review == TEXT("doormagiccompletereload")
                    || Review == TEXT("berserkwand") || Review == TEXT("berserkwandreload")
                    || Review == TEXT("dispeleffects") || Review == TEXT("dispeleffectsreload")
                    || Review == TEXT("controlwands") || Review == TEXT("controlwandsreload")
                    || Review == TEXT("runeprojectiles") || Review == TEXT("runeprojectilesreload")
                    || Review == TEXT("confusionwand") || Review == TEXT("confusionwandreload")
                    || Review == TEXT("resistanceitems") || Review == TEXT("resistanceitemsreload")
                    || Review == TEXT("ammobanner") || Review == TEXT("utilityitems") || Review == TEXT("utilityitemsreload")
                    || Review == TEXT("towninn") || Review == TEXT("towninnreload")
                    || Review == TEXT("revive") || Review == TEXT("revivereload")
                    || Review == TEXT("musictravel") || Review == TEXT("characterpath") || Review == TEXT("characterreload")
                    || Review == TEXT("classequipment") || Review == TEXT("pendingcharacter") || Review == TEXT("elementalmelee") || Review == TEXT("projectilewands") || Review == TEXT("runeownership") || Review == TEXT("runelegacy") || Review == TEXT("elymaspresentation") || Review == TEXT("templegenerator") || Review == TEXT("undeadwizardgenerator") || Review == TEXT("infinitegenerator") || Review == TEXT("lavaterrain")
                    || Review == TEXT("churchpassages") || Review == TEXT("churchkeyreload") || Review == TEXT("churchdoorreload")
                    || Review == TEXT("churchknights") || Review == TEXT("churchjourney") || Review == TEXT("churchl20reload")
                    || Review == TEXT("churchscenery") || Review == TEXT("churchl20scenery")
                    || Review == TEXT("churchl20exit") || Review == TEXT("churchl60reload") || Review == TEXT("classichud")
                    || Review == TEXT("churchl60puzzles") || Review == TEXT("churchl60relic")
                    || Review == TEXT("churchl60return") || Review == TEXT("churchl60empty")
                    || Review == TEXT("andrewpreparedchain") || Review == TEXT("elmorepreparedchain") || Review == TEXT("lostcitypreparedchain") || Review == TEXT("destructionpreparedchain")
                    || Review == TEXT("elmorelaunch") || Review == TEXT("elmorel64") || Review == TEXT("elmorel64reload")
                    || Review == TEXT("elmorel65") || Review == TEXT("elmorel65reload")
                    || Review == TEXT("elmorecombat64") || Review == TEXT("elmorecombat65")
                    || Review == TEXT("elmorel65exit") || Review == TEXT("elmorel34") || Review == TEXT("elmorel151reload")
                    || Review == TEXT("elmorel151exit") || Review == TEXT("elmorel152") || Review == TEXT("elmorel153puzzles")
                    || Review == TEXT("elmoreorb") || Review == TEXT("elmoreorbreturn") || Review == TEXT("elmoreorbempty")
                    || Review==TEXT("l12recoverybody")
                    || Review.StartsWith(TEXT("undead")) || Review.StartsWith(TEXT("temple")) || Review.StartsWith(TEXT("campaign")) || Review.StartsWith(TEXT("named")))
                {
                    bStarted = StartNativeWadExtensionReview(InWorld, Output, ImageSize, Review);
                }
                else if (Review == TEXT("route") || Review == TEXT("link") || Review == TEXT("slice")
                    || Review == TEXT("secondmap") || Review == TEXT("campaign") || Review == TEXT("checkpoint"))
                {
                    bStarted = StartNativeWadWalkReview(InWorld, Output, ImageSize, Review == TEXT("link"), Review == TEXT("slice"),
                        Review == TEXT("secondmap"), Review == TEXT("campaign"), Review == TEXT("checkpoint"));
                }
            }
            if (!bStarted)
            {
                UE_LOG(LogTemp, Error, TEXT("AA.ExportNativeWadPortReview <ReviewMode> <OutputPng> [ImageSize] requires a supported mode and its native level. See PLAN.md for review commands."));
                UE_LOG(LogTemp, Display, TEXT("Native WAD port review finished"));
            }
            return true;
        }
        else if (FParse::Command(&Cmd, TEXT("AA.EXPORTPERSPECTIVEREVIEW")))
        {
            FString WadPath = FParse::Token(Cmd, false);
            FString MapName = FParse::Token(Cmd, false);
            FString OutputPath = FParse::Token(Cmd, false);
            FString SizeToken = FParse::Token(Cmd, false);
            const bool bTextured = FParse::Command(&Cmd, TEXT("TEXTURED"));

            if (WadPath.IsEmpty() || MapName.IsEmpty() || OutputPath.IsEmpty())
            {
                Ar.Log(TEXT("Usage: AA.ExportPerspectiveReview <WadPath> <MapName> <OutputPng> [ImageSize] [Textured]"));
                return true;
            }

            WadPath = ResolvePathOrProjectRelative(WadPath);
            OutputPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), OutputPath);
            MapName = SanitizeMapMarker(MapName);

            if (!FPaths::FileExists(WadPath))
            {
                Ar.Log(*FString::Printf(TEXT("WAD file not found: %s"), *WadPath));
                return true;
            }

            const int32 ImageSize = SizeToken.IsEmpty() ? 1600 : FMath::Max(256, FCString::Atoi(*SizeToken));
            if (!ExportPerspectiveReviewImage(InWorld, WadPath, MapName, OutputPath, ImageSize, Ar, INDEX_NONE, 0, bTextured))
            {
                Ar.Log(TEXT("AA.ExportPerspectiveReview failed during capture."));
            }
            return true;
        }
        return false; // not our command
    }
};

IMPLEMENT_MODULE(FAAOriginalModule, AAOriginal)
