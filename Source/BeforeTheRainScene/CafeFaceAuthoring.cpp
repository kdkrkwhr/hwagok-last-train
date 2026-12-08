#include "CasualHeroine.h"

#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "MeshDescription.h"
#include "SkeletalMeshAttributes.h"

namespace
{
float Bell(float Distance,float Radius)
{
    return FMath::Exp(-.5f*FMath::Square(Distance/Radius));
}
struct FFaceLandmarks
{
    FVector3f Eye, Nose, Mouth, Brow, Chin;
};
bool LocateLandmarks(const FMeshDescription& Mesh,FFaceLandmarks& Out)
{
    const FSkeletalMeshConstAttributes Attributes(Mesh);
    const auto Names=Attributes.GetPolygonGroupMaterialSlotNames();
    const auto UVs=Attributes.GetVertexInstanceUVs();
    const auto Points=Mesh.GetVertexPositions();
    const FVector2f Targets[]={{.36f,.374f},{.500f,.474f},{.500f,.583f},{.37f,.310f},{.50f,.675f}};
    FVector3f Found[5]{};
    float Best[]={1.f,1.f,1.f,1.f,1.f};
    for (const FTriangleID Tri : Mesh.Triangles().GetElementIDs())
    {
        if (Names[Mesh.GetTrianglePolygonGroup(Tri)]!=FName(TEXT("lambert3SG1"))) continue;
        for (const auto Corner : Mesh.GetTriangleVertexInstances(Tri))
        {
            const auto UV=UVs.Get(Corner,0);
            const auto P=Points[Mesh.GetVertexInstanceVertex(Corner)];
            for (int32 I=0;I<5;++I)
            {
                const float Dist=(UV-Targets[I]).SizeSquared();
                if (Dist<Best[I]) {Best[I]=Dist; Found[I]=P;}
            }
        }
    }
    for (float Dist: Best) if (Dist>.008f) return false;
    Out={Found[0],Found[1],Found[2],Found[3],Found[4]};
    return true;
}
FVector3f IdentityPosition(FVector3f P,int32 Style,const FFaceLandmarks& Land)
{
    const float X=P.X, A=FMath::Abs(X), Z=P.Z;
    if (Z<Land.Chin.Z-4.f || Z>Land.Brow.Z+6.5f || P.Y<-8.f) return P;
    const float Front=FMath::SmoothStep(-7.f,2.f,P.Y);
    const float EyeX=FMath::Abs(Land.Eye.X);
    const float Orb=Bell(A-EyeX,2.0f)*Bell(Z-Land.Eye.Z,1.8f);
    const float Tip=Bell(X,1.35f)*Bell(Z-Land.Nose.Z,.95f);
    const float Bridge=Bell(X,.88f)*Bell(Z-Land.Nose.Z-1.1f,2.0f);
    const float Wings=Bell(X,1.85f)*Bell(Z-Land.Nose.Z+.32f,.90f);
    const float Lip=Bell(X,2.65f)*Bell(Z-Land.Mouth.Z,1.0f);
    const float Jaw=Bell(Z-Land.Chin.Z-1.65f,2.35f)*FMath::SmoothStep(1.f,4.6f,A);
    const float Chin=Bell(X,3.6f)*Bell(Z-Land.Chin.Z,1.85f);
    const float Cheek=Bell(A-4.55f,2.4f)*Bell(Z-Land.Eye.Z+2.45f,2.4f);
    const float Brow=Bell(A-EyeX,2.1f)*Bell(Z-Land.Brow.Z,.7f);
    const float BrowArch=Brow*Bell(A-EyeX-.70f,1.08f);
    const float MouthCorner=Bell(A-2.15f,.68f)*Bell(Z-Land.Mouth.Z,.70f);
    const float Corner=FMath::Clamp((A-EyeX)/1.5f,-1.f,1.f);
    const float Lid=FMath::Clamp((Z-Land.Eye.Z)/.55f,-1.f,1.f);
    const float LipHalf=FMath::Clamp((Z-Land.Mouth.Z)/.56f,-1.f,1.f);
    FVector3f D=FVector3f::ZeroVector;
    // Values are in mesh-space centimetres. Keep the cornea and its surrounding lids
    // together, and distribute jaw changes across the cheek rather than pinching the tip.
    if (Style==0) // Seoyeon: oval jaw, calm almond eyes, compact nose
    {
        D.X=X*(-.055f*Jaw-.025f*Cheek-.055f*Wings+.025f*Lip);
        D.Y=.16f*Cheek-.42f*Bridge-.43f*Tip+.09f*Lip;
        D.Z=.34f*Chin+.16f*Lip+.21f*Tip+Orb*(.04f*Corner-.045f*Lid)+.14f*MouthCorner-.09f*BrowArch;
    }
    else if (Style==1) // soft rounded cheeks; a gentler downward tilt at the outer lid
    {
        D.X=X*(.014f*Jaw+.022f*Cheek-.08f*Wings-.058f*Lip)+FMath::Sign(X)*.055f*Orb;
        D.Y=.23f*Cheek-.54f*Bridge-.51f*Tip+.13f*Lip;
        D.Z=.48f*Chin+.26f*Lip+.22f*Tip+Orb*(.025f*Lid-.095f*Corner)+.08f*LipHalf*Lip+.12f*MouthCorner-.24f*BrowArch;
    }
    else if (Style==2) // lifted apples and a wider, slightly asymmetric smile
    {
        D.X=X*(-.03f*Jaw+.032f*Cheek+.10f*Lip-.035f*Wings)+FMath::Sign(X)*.08f*Orb;
        D.Y=.30f*Cheek-.37f*Bridge-.39f*Tip+.12f*Lip;
        D.Z=.53f*Chin+.20f*Lip+.32f*Tip+.20f*Cheek+Orb*(.045f*Lid+.075f*Corner)+.06f*LipHalf*Lip
            +(.38f+.045f*FMath::Sign(X))*MouthCorner-.13f*BrowArch;
    }
    else // defined cheekbone and straighter jaw; lift the corners without narrowing the eyes
    {
        D.X=X*(-.075f*Jaw-.018f*Cheek-.095f*Wings+.045f*Lip);
        D.Y=-.16f*Bridge-.26f*Tip+.23f*Cheek+.075f*Lip+.08f*Chin;
        D.Z=.14f*Chin+.07f*Lip+.14f*Tip+.17f*Cheek+Orb*(.15f*Corner-.055f*Lid)+.12f*Brow*Corner
            +(.10f+.06f*FMath::Sign(X))*MouthCorner-.08f*LipHalf*Lip;
    }
    return P+D*Front;
}
}

bool ACasualHeroine::SculptFaceIdentity(USkeletalMesh* Source,USkeletalMesh* Target,int32 Style)
{
    if (!Source || !Target || Source==Target || Style<0 || Style>3) return false;
    const auto* Base=Source->GetMeshDescription(0);
    FFaceLandmarks L{};
    if (!Base || !LocateLandmarks(*Base,L)) return false;
    UE_LOG(LogTemp,Display,TEXT("CAFE_LANDMARKS style=%d eye=%s nose=%s mouth=%s chin=%s"),Style,*L.Eye.ToString(),*L.Nose.ToString(),*L.Mouth.ToString(),*L.Chin.ToString());
    Target->Modify();
    int32 Changed=0;
    for (int32 LOD=0;LOD<Source->GetLODNum();++LOD)
    {
        const auto* Original=Source->GetMeshDescription(LOD);
        auto* Result=Target->GetMeshDescription(LOD);
        if (!Original || !Result) continue;
        Target->ModifyMeshDescription(LOD);
        const FSkeletalMeshConstAttributes From(*Original);
        FSkeletalMeshAttributes To(*Result);
        const auto Rest=Original->GetVertexPositions();
        auto Position=Result->GetVertexPositions();
        for (auto Id:Result->Vertices().GetElementIDs())
            Position[Id]=IdentityPosition(Rest[Id],Style,L);
        // Rebase authored blink, iris and speech deltas onto the sculpted rest face.
        for (auto Name:From.GetMorphTargetNames())
        {
            const auto Src=From.GetVertexMorphPositionDelta(Name);
            auto Dst=To.GetVertexMorphPositionDelta(Name);
            if (!Src.IsValid() || !Dst.IsValid()) continue;
            for (auto Id:Result->Vertices().GetElementIDs())
            {
                const FVector3f Delta=Src[Id];
                Dst[Id]=Delta.IsNearlyZero()?FVector3f::ZeroVector:IdentityPosition(Rest[Id]+Delta,Style,L)-Position[Id];
            }
        }
        if (!Target->CommitMeshDescription(LOD)) return false;
        ++Changed;
    }
    Target->PostEditChange();
    return Changed!=0;
}

bool ACasualHeroine::PaintFaceAtlas(UTexture2D* Source,UTexture2D* Target,int32 Style,bool bPigment)
{
    if (!Source || !Target || Source==Target || Style<0 || Style>3) return false;
    const int32 W=Source->Source.GetSizeX(),H=Source->Source.GetSizeY();
    const int32 Stride=Source->Source.GetBytesPerPixel();
    if (bPigment && Source->Source.GetFormat()!=TSF_BGRA8) return false;
    TArray64<uint8> Src;
    if (!Source->Source.GetMipData(Src,0) || Src.Num()!=int64(W)*H*Stride) return false;
    Target->Modify();
    TArray64<uint8> Dest=Src;
    // All of these coordinates are on the supplied 4K face UV layout.
    // Clone adjacent cheek texels on all three PBR maps to remove the fixed beauty mark.
    auto ellipse=[](float X,float Y,float CX,float CY,float RX,float RY){
        const float R=FMath::Square((X-CX)/RX)+FMath::Square((Y-CY)/RY);
        return 1.f-FMath::SmoothStep(.42f,1.f,R);
    };
    for (int32 Y=FMath::FloorToInt(.18f*H);Y<FMath::CeilToInt(.77f*H);++Y)
        for (int32 X=FMath::FloorToInt(.14f*W);X<FMath::CeilToInt(.86f*W);++X)
        {
            const float U=(X+.5f)/W,V=(Y+.5f)/H;
            const int64 I=(int64(Y)*W+X)*Stride;
            const float Mole=ellipse(U,V,.6768f,.4357f,.0105f,.0125f)*(Style==0 && bPigment?.55f:1.f);
            if (Mole>0.f)
            {
                const int64 Patch=(int64(Y+H/600)*W+X-W/65)*Stride;
                for (int32 C=0;C<Stride;++C)
                    Dest[I+C]=uint8(FMath::RoundToInt(FMath::Lerp(float(Src[I+C]),float(Src[Patch+C]),Mole)));
            }
            if (!bPigment) continue;
            const float Face=ellipse(U,V,.50f,.45f,.355f,.353f);
            if (Face<=0) continue;
            FVector3f Color(Dest[I+2],Dest[I+1],Dest[I]);
            const float Side=FMath::Abs(U-.50f);
            const float LipMask=ellipse(U,V,.50f,.584f,.094f,.043f);
            const float Blush=ellipse(Side,V,.144f,.450f,.098f,.053f);
            // The source has a broad charcoal halo baked into both lids. Sample this
            // face's forehead and cheek on the same UV column, retaining the lash seam.
            const float EyeShadow=ellipse(Side,V,.137f,.368f,.110f,.065f);
            if (EyeShadow>0.f)
            {
                auto sample=[&](float Offset)
                {
                    const int64 J=(int64(Y+FMath::RoundToInt(Offset*H))*W+X)*Stride;
                    return FVector3f(Src[J+2],Src[J+1],Src[J]);
                };
                const FVector3f Skin=FMath::Lerp(sample(-.101f),sample(.096f),.48f);
                const float Lash=Bell(V-.378f,.004f)*Bell(Side-.136f,.068f);
                const float UpperFold=Bell(V-.362f,.012f)*Bell(Side-.138f,.054f);
                const FVector3f Crease=Style==3?FVector3f(18,22,19):FVector3f(10,16,14);
                Color=FMath::Lerp(Color,Skin-Crease*UpperFold,EyeShadow*(1.f-.91f*Lash)*(Style==3?.77f:.90f));
            }
            const FVector3f Complexion[]={ {3,3,2},{4,4,3},{4,2,0},{2,2,2} };
            const FVector3f Rouge[]={ {5,-1,0},{4,0,1},{8,-1,-2},{4,-1,1} };
            const FVector3f LipTint[]={ {13,4,4},{15,7,6},{20,6,1},{12,1,5} };
            Color+=Face*Complexion[Style]+Blush*Rouge[Style]+LipMask*LipTint[Style];
            if (Style==2 && V>.396f && V<.469f && Side<.235f)
            {
                // Sparse freckles on the bridge and inner cheeks, deterministic in UV space.
                const int32 GX=FMath::FloorToInt(U*270.f),GY=FMath::FloorToInt(V*270.f);
                uint32 Hash=uint32(GX)*1597334677u ^ uint32(GY)*3812015801u;
                Hash=(Hash^(Hash>>16))*2246822519u;
                if ((Hash&255)<32)
                {
                    const float DX=U*270.f-GX-(.25f+((Hash>>8)&255)/510.f);
                    const float DY=V*270.f-GY-(.25f+((Hash>>16)&255)/510.f);
                    const float Spot=1.f-FMath::SmoothStep(.003f,.048f,DX*DX+DY*DY);
                    const float Fade=ellipse(U,V,.5f,.437f,.239f,.047f);
                    Color-=FVector3f(8,7,6)*Spot*Fade;
                }
            }
            for (int32 C=0;C<3;++C) Dest[I+2-C]=uint8(FMath::Clamp(FMath::RoundToInt(Color[C]),0,255));
        }
    Target->Source.Init(W,H,1,1,Source->Source.GetFormat(),Dest.GetData());
    Target->PostEditChange();
    Target->MarkPackageDirty();
    return true;
}
#endif
