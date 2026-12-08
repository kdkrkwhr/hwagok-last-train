#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
void DressMetroEntrance(ARainStagePortal& Gate)
{
    if (Gate.ActorHasTag(TEXT("RainMetroFacade"))) return;
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (!Cube || !Base) return;
    const FColor Steel(164,182,190), Concrete(108,132,140), Shadow(25,41,53),
        Glass(46,83,99), Chalk(216,233,229), Violet(115,83,171), Yellow(232,190,87);
    const double FloorOffset=-117.; // Existing portal is centered 117 cm over the courtyard floor.
    auto Part=[&](FVector Position,FVector Size,FColor Color, UStaticMesh* Mesh=nullptr)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(&Gate);
        Gate.AddInstanceComponent(Piece);
        Piece->SetupAttachment(Gate.GetRootComponent());
        Piece->SetStaticMesh(Mesh ? Mesh : Cube);
        Piece->SetRelativeLocation(Position+FVector(0,0,FloorOffset));
        Piece->SetRelativeScale3D(Size/100.);
        Piece->SetCollisionProfileName(TEXT("NoCollision"));
        Piece->SetGenerateOverlapEvents(false);
        if (auto* Paint=UMaterialInstanceDynamic::Create(Base,Piece))
        {
            Paint->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
            Piece->SetMaterial(0,Paint);
        }
        Piece->RegisterComponent();
        return Piece;
    };
    auto Sign=[&](FVector Position,const TCHAR* Caption,float Size,FColor Color)
    {
        auto* Name=NewObject<UTextRenderComponent>(&Gate);
        Gate.AddInstanceComponent(Name);
        Name->SetupAttachment(Gate.GetRootComponent());
        Name->SetRelativeLocationAndRotation(Position+FVector(0,0,FloorOffset),FRotator(0,180,0));
        Name->SetText(FText::FromString(Caption));
        Name->SetHorizontalAlignment(EHTA_Center);
        Name->SetVerticalAlignment(EVRTA_TextCenter);
        Name->SetWorldSize(Size);
        Name->SetTextRenderColor(Color);
        Name->RegisterComponent();
    };

    // Only the old station-side skins from the authored courtyard are hidden. Its collision and
    // the existing approach trigger remain unchanged; the bookshop and other roofs are untouched.
    TArray<AStaticMeshActor*> OldFacade;
    UStaticMeshComponent* HangulPlaque=nullptr;
    for (TActorIterator<AStaticMeshActor> It(Gate.GetWorld());It;++It)
    {
        auto* Old=*It;
        if (Old->GetLevel()!=Gate.GetLevel()) continue;
        const FVector Delta=Gate.GetActorTransform().InverseTransformPosition(Old->GetActorLocation());
        if (Delta.X<4. || Delta.X>114. || FMath::Abs(Delta.Y)>495. || Delta.Z<-116.) continue;
        auto* Surface=Old->GetStaticMeshComponent();
        if (!Surface) continue;
        const FString Finish=GetPathNameSafe(Surface->GetMaterial(0));
        if (!Finish.StartsWith(TEXT("/Game/Framework/Stages/Courtyard/"))) continue;
        OldFacade.Add(Old);
        if (Finish.Contains(TEXT("M_SignStation"))) HangulPlaque=Surface;
    }

    // Street entrance: flat steel canopy, glazed wings and a dark recessed concourse.
    Part({81,0,142},{18,1060,285},Shadow);
    for (float Side : {-1.f,1.f})
    {
        Part({53,Side*337.f,122},{26,322,244},Concrete);
        Part({37,Side*337.f,32},{12,320,64},Shadow);
        for (float Offset : {224.f,303.f,382.f,460.f})
        {
            Part({37,Side*Offset,166},{7,67,121},Shadow);
            Part({31,Side*Offset,167},{6,60,113},Glass);
            Part({27,Side*Offset,213},{2,58,2},Steel);
            Part({27,Side*Offset,132},{2,57,3},Concrete);
        }
        Part({13,Side*182.f,139},{38,27,278},Steel);
        Part({-8,Side*182.f,148},{4,10,236},Chalk);
        Part({28,Side*141.f,86},{7,6,10},Yellow);
        // Rails occupy only the edge of the actual entrance aperture.
        Part({18,Side*156.f,100},{118,5,5},Steel);
        for (float X : {-28.f,25.f,72.f}) Part({X,Side*156.f,52},{4,4,101},Steel);
    }
    Part({34,0,278},{166,1054,20},Steel);
    Part({-53,0,279},{10,1059,17},Violet);
    Part({-30,0,262},{92,1040,9},Shadow);
    Part({-41,0,254},{10,1022,4},Chalk);
    Part({49,0,229},{14,335,46},Shadow);
    Part({65,0,18},{27,308,36},Concrete);
    Part({72,0,107},{14,246,177},Glass);
    for (float Side : {-1.f,1.f})
    {
        Part({62,Side*62.f,108},{8,114,174},Shadow);
        Part({56,Side*64.f,139},{4,103,91},Glass);
        Part({53,Side*64.f,176},{3,93,3},Steel);
        Part({52,Side*16.f,105},{4,4,30},Steel);
        Part({47,Side*74.f,39},{5,108,6},Violet);
    }
    Part({29,0,1},{116,292,2},Shadow);
    for (int32 I=-8;I<=8;++I)
        Part({-22,I*15.f,2},{13,8,2},Yellow);
    Part({-45,-270,242},{14,81,65},Violet);
    Sign({-55,-270,242},TEXT("05"),28,Chalk);
    Part({-45,270,242},{14,111,65},Violet);
    Sign({-55,270,250},TEXT("B1"),22,Chalk);
    Sign({-55,270,229},TEXT("PLATFORM"),11,Chalk);
    Part({-43,0,228},{13,351,59},Shadow);
    if (HangulPlaque && HangulPlaque->GetStaticMesh())
    {
        auto* Plaque=Part({-51,0,229},{100,100,100},Shadow,HangulPlaque->GetStaticMesh());
        Plaque->SetWorldRotation(HangulPlaque->GetComponentRotation());
        Plaque->SetRelativeScale3D(HangulPlaque->GetComponentTransform().GetScale3D()*1.18);
        Plaque->SetMaterial(0,HangulPlaque->GetMaterial(0));
    }
    else Sign({-51,0,229},TEXT("HWAGOK STATION"),24,Chalk);
    for(float Y : {-234.f,0.f,234.f})
    {
        auto* Light=NewObject<UPointLightComponent>(&Gate);
        Gate.AddInstanceComponent(Light);
        Light->SetupAttachment(Gate.GetRootComponent());
        Light->SetRelativeLocation(FVector(-31,Y,245.+FloorOffset));
        Light->SetLightColor(FLinearColor(.76f,.86f,1.f));
        Light->SetIntensity(710.f);
        Light->SetAttenuationRadius(300.f);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    }
    for (auto* Old : OldFacade) Old->SetActorHiddenInGame(true);
    Gate.Tags.Add(TEXT("RainMetroFacade"));
    UE_LOG(LogTemp,Display,TEXT("RAIN_METRO_FACADE hidden_old_panels=%d hangul=%d"),OldFacade.Num(),HangulPlaque!=nullptr);
}
}
