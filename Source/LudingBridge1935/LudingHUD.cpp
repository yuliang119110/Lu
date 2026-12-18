#include "LudingHUD.h"
#include "LudingHeroPawn.h"
#include "BridgeTraverse.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture.h"
#include "Slate/WidgetRenderer.h"
#include "Components/StereoLayerComponent.h"
#include "GameFramework/WorldSettings.h"
#include "StereoRendering.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWeakWidget.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"

namespace BridgeUI
{
const FLinearColor Paper(.955f,.932f,.822f);
const FLinearColor Brass(.986f,.674f,.288f);
const FLinearColor Sea(.286f,.875f,.766f);
const FLinearColor Muted(.615f,.718f,.728f);
const FLinearColor Warning(1.f,.363f,.157f);
const FLinearColor Ink(.008f,.019f,.025f,.82f);
const FLinearColor Line(.238f,.318f,.329f,.58f);
const FLinearColor Transparent(.007f,.016f,.022f,0.f);

FString Clock(float Seconds)
{
	const int32 Elapsed=FMath::Max(0,FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"),Elapsed/60,Elapsed%60);
}

FSlateFontInfo InterfaceFont()
{
	FString Path=FPaths::EngineContentDir()/TEXT("Slate/Fonts/DroidSansFallback.ttf");
#if PLATFORM_MAC
	const FString Heiti=TEXT("/System/Library/Fonts/STHeiti Medium.ttc");
	if (FPaths::FileExists(Heiti)) Path=Heiti;
#endif
	if (!FPaths::FileExists(Path)) return FCoreStyle::GetDefaultFontStyle("Bold",12);
	TSharedPtr<const FCompositeFont> Face=MakeShared<FCompositeFont>(FName(TEXT("Regular")),Path,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
	return FSlateFontInfo(Face,12.f,TEXT("Regular"));
}

// All anchors and line widths share one logical viewport. This keeps the link
// markers beside their alert text at different PIE resolutions and DPI scales.
class FDisplay
{
	const FGeometry& G;
	FSlateWindowElementList& Out;
	const FLudingHUDSnapshot& S;
	ALudingHUD* OwnerHud=nullptr;
	const FSlateBrush* White=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	const FSlateFontMeasure& Measure;
	FSlateFontInfo Face;
	int32 Layer;
	float Scale,Width,Height,X,Y,CX,CY,Right,Base;
	FPaintGeometry Rect(float X0,float Y0,float W,float H) const
	{
		return G.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(Scale,FVector2f(X0*Scale,Y0*Scale)));
	}
	void Box(float Left,float Top,float W,float H,FLinearColor Color,int32 Z=0)
	{
		if (W<=0 || H<=0) return;
		FSlateDrawElement::MakeBox(Out,Layer+Z,Rect(Left,Top,W,H),White,ESlateDrawEffect::None,Color);
	}
	void Image(UTexture2D* Texture,float Left,float Top,float W,float H,FLinearColor Tint=FLinearColor::White,int32 Z=0)
	{
		if (!Texture || W<=0.f || H<=0.f) return;
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize=FVector2D(W,H);
		Brush.DrawAs=ESlateBrushDrawType::Image;
		FSlateDrawElement::MakeBox(Out,Layer+Z,Rect(Left,Top,W,H),&Brush,ESlateDrawEffect::None,Tint);
	}
	void Shade(float Left,float Top,float W,float H,FLinearColor A,FLinearColor B,EOrientation Axis=Orient_Vertical)
	{
		TArray<FSlateGradientStop> Stops;
		Stops.Emplace(FVector2f(0,0),A);
		Stops.Emplace(FVector2f(W,H),B);
		FSlateDrawElement::MakeGradient(Out,Layer,Rect(Left,Top,W,H),MoveTemp(Stops),Axis);
	}
	void Stroke(float Ax,float Ay,float Bx,float By,FLinearColor Color,float Thick=1.5f)
	{
		TArray<FVector2f> Points{FVector2f(Ax,Ay),FVector2f(Bx,By)};
		FSlateDrawElement::MakeLines(Out,Layer+2,Rect(0,0,Width,Height),MoveTemp(Points),ESlateDrawEffect::None,Color,true,Thick);
	}
	float Size(const FString& Msg,float Pt)
	{
		Face.Size=Pt;
		return float(Measure.Measure(Msg,Face).X);
	}
	void Text(float Left,float Mid,const FString& Msg,float Pt,FLinearColor Color=Paper,float Anchor=0,float Max=0)
	{
		if (Msg.IsEmpty()) return;
		Face.Size=Pt;
		auto Area=Measure.Measure(Msg,Face);
		if (Max>0 && Area.X>Max)
		{
			Face.Size=Pt*Max/Area.X;
			Area=Measure.Measure(Msg,Face);
		}
		const float Tx=Left-float(Area.X)*Anchor,Ty=Mid-float(Area.Y)*.5f;
		FSlateDrawElement::MakeText(Out,Layer+3,Rect(Tx,Ty+1.1f,Area.X+3,Area.Y+3),Msg,Face,ESlateDrawEffect::None,FLinearColor(.001f,.002f,.002f,.78f*Color.A));
		FSlateDrawElement::MakeText(Out,Layer+4,Rect(Tx,Ty,Area.X+3,Area.Y+3),Msg,Face,ESlateDrawEffect::None,Color);
	}
	void Key(float Left,float Mid,const FString& Title,float W,bool Active=false)
	{
		Box(Left,Mid-11,W,22,Active ? FLinearColor(.051f,.194f,.174f,.98f) : FLinearColor(.085f,.143f,.158f,.9f),1);
		Box(Left,Mid+10,W,1.3f,Active ? Sea : Line,2);
		Text(Left+W*.5f,Mid,Title,11.5f,Active ? Sea : Paper,.5f);
	}
	void Message(const FString& Msg,float Mid,FLinearColor Color,float Alpha=1.f)
	{
		const float W=FMath::Min(566.f,Size(Msg,12.f)+38.f);
		Box(CX-W*.5f,Mid-16,W,32,FLinearColor(.005f,.012f,.017f,.79f*Alpha));
		Color.A=Alpha;
		Box(CX-W*.5f,Mid-16,3,32,Color,1);
		Text(CX,Mid,Msg,12.f,Color,.5f,W-27);
	}
	void Vignette()
	{
		const float Weak=.31f*FMath::Clamp((40.f-S.Health)*.025f,0.f,1.f);
		const float Alpha=FMath::Min(.49f,S.DamageFlashAlpha*.42f+Weak+(S.bHotChainBurning ? .22f : 0.f));
		if (Alpha<.01f) return;
		const FLinearColor Red(.54f,.026f,.014f,Alpha),Clear(.54f,.026f,.014f,0.f);
		const float D=FMath::Min(62.f,Height*.065f);
		Shade(0,0,Width,D,Red,Clear,Orient_Horizontal);
		Shade(0,Height-D,Width,D,Clear,Red,Orient_Horizontal);
		Shade(0,0,D,Height,Red,Clear);
		Shade(Width-D,0,D,Height,Clear,Red);
	}
	void Route()
	{
		Shade(X,Y,311,79,Ink,Transparent);
		Box(X,Y,3,79,Brass,1);
		Text(X+15,Y+18,FString::Printf(TEXT("0%d   /   %s"),S.CurrentStage,*S.StageTitle),12,Brass);
		const FString D=FString::Printf(TEXT("%.1f"),S.ProgressMeters);
		Text(X+14,Y+47,D,21);
		Text(X+23+Size(D,21),Y+50,TEXT("/ 102.5 米"),11,Muted);
		Box(X+15,Y+68,221,3,Line);
		Box(X+15,Y+68,221.f*S.ProgressMeters/102.5f,3,Brass,1);
		for (float Marker : {26.f,58.f,86.f})
			Box(X+14+221.f*Marker/102.5f,Y+66,2,7,Marker>S.ProgressMeters ? Muted : Brass,2);
		Shade(Right-213,Y,213,61,Transparent,Ink);
		Text(Right-12,Y+17,Clock(S.ElapsedBattleSeconds),16,Paper,1);
		Text(Right-12,Y+44,FString::Printf(TEXT("检查点   %.1f 米"),S.CheckpointMeters),11,Muted,1);
	}
	void Rails()
	{
		if (S.CurrentStage>=4)
		{
			Message(S.ObjectiveText,Y+24,Brass);
			return;
		}
		const float Left=CX-143,Top=Y+17;
		Box(Left-16,Y,318,43,FLinearColor(.008f,.018f,.022f,.65f));
		for (int32 I=0;I<9;++I)
		{
			const bool Here=I+1==S.CurrentChainNumber;
			const bool Alert=(S.WarningMask & (1<<I))!=0;
			const float B=Left+I*26;
			FLinearColor Tint=Here ? Sea : FLinearColor(.225f,.329f,.354f,.82f);
			if (Alert) Tint=(S.FiringMask & (1<<I)) ? Warning : Brass;
			const bool Broken=(S.bNearBrokenGap || S.bGapBlocked) && FBridgeTraverse::BrokenLane(I);
			if (Broken) Tint=FLinearColor(.48f,.115f,.045f,.88f);
			Box(B,Top,21,9,Tint,1);
			if (Here) Box(B+3,Top+13,15,2.6f,Paper,2);
			if (Broken)
			{
				Stroke(B+4,Top-1,B+17,Top+10,Paper);
				Stroke(B+17,Top-1,B+4,Top+10,Paper);
			}
			if (S.bNearHeat && I%3==1) Box(B,Top-5,21,3,Warning,2);
		}
		Text(Left+286,Y+21,FString::Printf(TEXT("%d 号索"),S.CurrentChainNumber),11.5f,Paper,1);
	}
	bool NeedsDetour() const
	{
		return (S.bNearBrokenGap || S.bGapBlocked) && FBridgeTraverse::BrokenLane(S.CurrentChainNumber-1);
	}
	void Guidance()
	{
		if (S.bBandaging) return;
		// Keep the horizon visible. Guidance follows the distance gauge, while
		// a brief confirmation under the clock can be read at the same time.
		auto Note=[this](const FString& Msg,FLinearColor Color)
		{
			const float W=FMath::Min(303.f,Size(Msg,12.f)+29.f);
			Shade(X,Y+83,W+37,32,Ink,Transparent);
			Box(X,Y+83,3,32,Color,1);
			Text(X+13,Y+99,Msg,12.f,Color,0,W-23);
		};
		if (NeedsDetour())
		{
			const bool GoLeft=S.CurrentChainNumber==4;
			const TCHAR* Move=S.bXR ? (GoLeft ? TEXT("摇杆向左") : TEXT("摇杆向右")) : (GoLeft ? TEXT("按 A") : TEXT("按 D"));
			const float Distance=FBridgeTraverse::GapStart*.01f-S.ProgressMeters;
			const FString Range=(S.bGapBlocked || Distance<.05f) ? TEXT("已到断口") :
				FString::Printf(TEXT("距断口 %.1f 米"),Distance);
			if (S.bLowHanging)
				Note(S.bXR ? TEXT("前方断索    松开 Y 后换索") : TEXT("前方断索    松开 C 后换索"),Warning);
			else Note(FString::Printf(TEXT("%s    %s 换到 %d 号索"),*Range,Move,GoLeft ? 3 : 6),Warning);
		}
		else if (S.bHotChainBurning && S.bLowHanging)
			Note(S.bXR ? TEXT("铁索发烫    松开 Y 后换索") : TEXT("铁索发烫    松开 C 后换索"),Warning);
		else if (S.bHotChainBurning)
			Note(S.bXR ? TEXT("铁索发烫    推动左摇杆换索") : TEXT("铁索发烫    按 A 或 D 换索"),Warning);
		else if (S.bNearBrokenGap && !S.bSupplied && S.ProgressMeters<64.2f)
			Note(TEXT("六号索有补给包    靠近拾取"),Sea);
		else if (S.bPlayerInDangerLane && !S.bLowHanging && S.CurrentStage<4)
			Note(S.bXR ? TEXT("当前索道危险    按住 Y 低伏") : TEXT("当前索道危险    按住 C 低伏"),Warning);
		else if (S.bNearBrokenGap)
			Note(TEXT("沿当前铁索通过断口"),Sea);
		else if (S.bNearHeat)
			Note(TEXT("橙线标记高温铁索"),Brass);
		else if (S.bXR && S.ElapsedBattleSeconds<8.f)
			Note(S.ObjectiveText,Paper);
		if (S.ToastAlpha>.02f && !S.ToastText.IsEmpty())
		{
			const float W=FMath::Min(S.bXR ? 303.f : 377.f,Size(S.ToastText,12.f)+30.f);
			auto Accent=S.ToastColor;
			Accent.A=S.ToastAlpha;
			Shade(Right-W-37,Y+65,W+37,32,Transparent,FLinearColor(.008f,.023f,.031f,.84f*S.ToastAlpha));
			Box(Right-3,Y+65,3,32,Accent,1);
			Text(Right-13,Y+81,S.ToastText,12.f,Accent,1,W-20);
		}
	}
	void Vitals()
	{
		const float Top=Base-95;
		Shade(X,Top,256,95,Ink,Transparent);
		const FLinearColor Life=S.Health<35.f ? Warning : S.Health<70.f ? Brass : Sea;
		for (int I=0;I<2;++I)
		{
			const float Mid=Top+17+I*26;
			const float V=I ? S.Stamina : S.Health;
			const float Limit=I ? S.MaxStamina : S.MaxHealth;
			const auto Col=I ? (V<25 ? Warning : Paper) : Life;
			Text(X+13,Mid,I ? TEXT("握力") : TEXT("生命"),11.5f,Muted);
			Box(X+59,Mid-3,108,6,Line);
			Box(X+59,Mid-3,108*FMath::Clamp(V/FMath::Max(1.f,Limit),0.f,1.f),6,Col,1);
			Text(X+207,Mid,FString::FromInt(FMath::CeilToInt(V)),12,Col,1);
		}
		Key(X+13,Top+75,S.bXR ? TEXT("X") : TEXT("H"),24,S.Health<S.MaxHealth && S.Bandages>0);
		Text(X+47,Top+75,FString::Printf(TEXT("绷带   %d"),S.Bandages),11.5f);
		if (!S.bXR && !S.bBandaging)
		{
			Key(X+123,Top+75,TEXT("P"),24);
			Text(X+156,Top+75,TEXT("操作"),11,Muted);
		}
	}
	void Tempo()
	{
		if (S.bBandaging)
		{
			Box(CX-136,Y+4,272,43,Ink,1);
			Text(CX,Y+20,FString::Printf(TEXT("包扎中      %d%%"),FMath::RoundToInt(S.WrapProgress*100)),13,Sea,.5f);
			Box(CX-115,Y+36,230,4,Line,1);
			Box(CX-115,Y+36,S.WrapProgress*230,4,Sea,2);
			return;
		}
		if (S.CurrentStage>=4 || S.bWeaponDrawn) return;
		const float M=Base-26;
		if (S.bLowHanging)
		{
			Message(S.bXR ? TEXT("低伏中    松开 Y 起身") : TEXT("低伏中    松开 C 起身"),M,S.Stamina<30.f ? Warning : Sea);
			return;
		}
		if (NeedsDetour() || S.bHotChainBurning) return;
		if (S.NextHand)
		{
			Box(CX-131,M-30,262,55,Ink);
			const FString Next=S.bXR ? (S.NextHand<0 ? TEXT("左手回拉") : TEXT("右手回拉"))
				: (S.NextHand<0 ? TEXT("左手  Q") : TEXT("右手  E"));
			Text(CX-115,M-12,Next,13,S.bOnBeat ? Sea : Muted);
			Text(CX+115,M-12,FString::Printf(TEXT("连续 %d 次"),S.CurrentRun),12,Brass,1);
			Box(CX-114,M+8,228,5,Line);
			constexpr float Start=228.f*.22f/.62f;
			Box(CX-114+Start,M+8,228-Start,5,Sea,1);
			Box(CX-116+228.f*FMath::Clamp(S.PullTime/.62f,0.f,1.f),M+3,4,15,Paper,2);
		}
		else if (S.ElapsedBattleSeconds<9.f || (!S.bMoving && S.ProgressMeters<12.f))
		{
			if (S.bXR) Message(TEXT("Y 低伏    X 包扎    B 校正朝向"),M,Paper);
			else Message(S.bMoving ? TEXT("交替按 Q 和 E 拉索加速") : S.ObjectiveText,M,Paper);
		}
	}
	void Status()
	{
		if (S.bBandaging) return;
		const float Mid=Base-23;
		if (S.bWeaponDrawn)
		{
			Shade(Right-257,Base-67,257,67,Transparent,Ink);
			Text(Right-12,Base-48,S.bReloading ? TEXT("装填中") : FString::Printf(TEXT("%d   /   %d"),S.AmmoInMag,S.ReserveAmmo),15,Paper,1);
			Text(Right-12,Mid,FString::Printf(TEXT("剩余   %d    |    已击倒   %d"),S.Grenades,S.EnemiesKnockedDown),11,Muted,1);
		}
		else if (!S.bXR)
		{
			if (S.CurrentStage>=4)
			{
				Shade(Right-224,Base-46,224,46,Transparent,Ink);
				Key(Right-196,Mid,TEXT("A / D"),51);
				Text(Right-135,Mid,TEXT("横移"),11.5f);
				Key(Right-99,Mid,TEXT("空格"),44);
				Text(Right-45,Mid,TEXT("跳跃"),11.5f);
				return;
			}
			if (S.bLowHanging) return;
			Shade(Right-224,Base-46,224,46,Transparent,Ink);
			Key(Right-179,Mid,TEXT("C"),24);
			Text(Right-145,Mid,TEXT("低伏"),11.5f);
			if (NeedsDetour())
			{
				Key(Right-94,Mid,S.CurrentChainNumber==4 ? TEXT("A") : TEXT("D"),24,true);
				Text(Right-60,Mid,TEXT("换索"),11.5f);
			}
			else
			{
				Key(Right-99,Mid,TEXT("空格"),44);
				Text(Right-45,Mid,TEXT("前扑"),11.5f);
			}
		}
	}
	void IntroPage()
	{
		const float MenuX=Width*.248f, MenuY=Height*.497f;
		const float MenuW=FMath::Min(Width*.34f,Height*.60f);
		Image(OwnerHud->GetMenuBackdrop(),0,0,Width,Height);
		Box(0,0,Width,Height,FLinearColor(.005f,.012f,.014f,.28f),1);
		Shade(0,0,Width*.62f,Height,FLinearColor(.006f,.010f,.012f,.95f),FLinearColor(.006f,.010f,.012f,0.f),Orient_Horizontal);
		Shade(0,Height*.78f,Width,Height*.22f,FLinearColor(.006f,.009f,.011f,0.f),FLinearColor(.004f,.007f,.009f,.62f));

		const float RuleY=MenuY-247.f;
		Stroke(MenuX-MenuW*.43f,RuleY,MenuX-55.f,RuleY,FLinearColor(.87f,.75f,.54f,.80f));
		Stroke(MenuX+55.f,RuleY,MenuX+MenuW*.43f,RuleY,FLinearColor(.87f,.75f,.54f,.80f));
		Text(MenuX,RuleY-2.f,TEXT("1935.05.29    ★    四川 · 大渡河"),13.f,Paper,.5f);

		const float LogoW=MenuW*.92f, LogoH=LogoW*.765f;
		Image(OwnerHud->GetTitleArtwork(),MenuX-LogoW*.5f,MenuY-221.f,LogoW,LogoH);
		const float SealX=MenuX+LogoW*.32f, SealY=MenuY-207.f;
		Box(SealX,SealY,28,48,FLinearColor(.54f,.047f,.024f,.96f),2);
		Box(SealX-3,SealY-3,34,54,FLinearColor(.82f,.22f,.12f,.55f),1);
		Text(SealX+14,SealY+15,TEXT("長"),12.f,Paper,.5f);
		Text(SealX+14,SealY+34,TEXT("征"),12.f,Paper,.5f);

		const float ButtonW=MenuW*.72f, ButtonH=ButtonW*.235f, ButtonY=MenuY+153.f;
		Image(OwnerHud->GetStartButtonArtwork(),MenuX-ButtonW*.5f,ButtonY-ButtonH*.5f,ButtonW,ButtonH);
		Text(MenuX-8.f,ButtonY,TEXT("开始游戏"),22.f,Paper,.5f);
		Stroke(MenuX+ButtonW*.30f,ButtonY-6.f,MenuX+ButtonW*.35f,ButtonY,Paper,2.4f);
		Stroke(MenuX+ButtonW*.35f,ButtonY,MenuX+ButtonW*.30f,ButtonY+6.f,Paper,2.4f);

		const float NavY=MenuY+237.f;
		const float NavGap=MenuW*.23f;
		Text(MenuX-NavGap*.50f,NavY,TEXT("▤  操作指南"),15.f,Paper,.5f);
		Box(MenuX-1.f,NavY-12.f,1.f,24.f,FLinearColor(.89f,.79f,.62f,.55f));
		Text(MenuX+NavGap*.50f,NavY,TEXT("◫  战地地图"),15.f,Paper,.5f);
		Text(MenuX,Height-34.f,S.bXR ? TEXT("右手 B 开始    左手 X 操作指南    左手菜单键查看战地地图") : TEXT("回车开始    M 查看战地地图"),11.5f,Muted,.5f);
	}

	void ModalFrame(const FString& Title,const FString& Eyebrow,float PanelW,float PanelH)
	{
		Box(0,0,Width,Height,FLinearColor(.003f,.008f,.010f,.79f));
		const float L=CX-PanelW*.5f,T=CY-PanelH*.5f;
		Box(L,T,PanelW,PanelH,FLinearColor(.018f,.031f,.031f,.98f),1);
		Box(L,T,PanelW,2.f,Brass,2);
		Box(L+8,T+8,PanelW-16,PanelH-16,FLinearColor(.82f,.70f,.49f,.18f),1);
		Text(L+32,T+31,Eyebrow,11.5f,Brass);
		Text(CX,T+68,Title,25.f,Paper,.5f);
		Box(L+34,T+94,PanelW-68,1.f,Line,1);
	}

	void BattleMapPage()
	{
		const float PanelW=FMath::Min(970.f,Width-48.f), PanelH=FMath::Min(574.f,Height-34.f);
		ModalFrame(TEXT("战地地图"),TEXT("泸定桥前线  /  1935.05"),PanelW,PanelH);
		const float L=CX-PanelW*.5f,T=CY-PanelH*.5f;
		const float MapX=L+36.f,MapY=T+115.f,MapW=PanelW-72.f,MapH=MapW*.2456f;
		Image(OwnerHud->GetBattleMapArtwork(),MapX,MapY,MapW,MapH);
		Box(MapX,MapY,MapW,MapH,FLinearColor(.025f,.035f,.030f,.08f),2);
		for (const float P : {.08f,.53f,.92f})
		{
			const float DotX=MapX+MapW*P;
			Box(DotX-4.f,MapY+MapH*.52f-4.f,8.f,8.f,Warning,4);
			Box(DotX-1.f,MapY+MapH*.52f-1.f,2.f,2.f,Paper,5);
		}
		const float LabelY=MapY+MapH+24.f;
		Text(MapX+MapW*.08f,LabelY,TEXT("西岸营地"),14.f,Paper,.5f);
		Text(MapX+MapW*.53f,LabelY,TEXT("桥中接应点"),14.f,Paper,.5f);
		Text(MapX+MapW*.92f,LabelY,TEXT("东岸桥楼"),14.f,Paper,.5f);
		Text(CX,T+PanelH-81.f,TEXT("由西岸营地穿过桥门，沿铁索跨越大渡河。桥中红旗是接应点，抵达对岸桥楼即可完成任务。"),13.f,Paper,.5f,PanelW-92.f);
		const FString Hint=OwnerHud->HasMissionStarted()
			? (S.bXR ? TEXT("左手菜单键  关闭地图") : TEXT("M / Esc 关闭地图"))
			: (S.bXR ? TEXT("右手 B 返回主菜单") : TEXT("返回主菜单"));
		Text(CX,T+PanelH-35.f,Hint,12.f,Brass,.5f);
		const float CloseX=L+PanelW-31.f;
		Stroke(CloseX-7.f,T+25.f,CloseX+7.f,T+39.f,Muted,1.6f);
		Stroke(CloseX+7.f,T+25.f,CloseX-7.f,T+39.f,Muted,1.6f);
	}

	void GuidePage()
	{
		const float PanelW=FMath::Min(700.f,Width-48.f), PanelH=FMath::Min(548.f,Height-34.f);
		ModalFrame(TEXT("操作指南"),TEXT("出发前  /  操作说明"),PanelW,PanelH);
		const float L=CX-PanelW*.5f,T=CY-PanelH*.5f;
		const TCHAR* DesktopKeys[]={TEXT("W / S"),TEXT("A / D"),TEXT("Q / E"),TEXT("C"),TEXT("空格"),TEXT("H"),TEXT("V"),TEXT("M")};
		const TCHAR* DesktopHelp[]={TEXT("沿铁索前进或后退"),TEXT("移到相邻铁索，断口处换索绕行"),TEXT("交替拉索；白线进入绿色区间时换手"),TEXT("按住低伏，松开后起身"),TEXT("向前扑越障碍，消耗握力"),TEXT("包扎恢复生命，受击中断会保留绷带"),TEXT("切换第一人称与全身视角"),TEXT("查看战地地图；再按一次返回任务")};
		const TCHAR* XRKeys[]={TEXT("左摇杆"),TEXT("左握把 / 右摇杆键"),TEXT("左摇杆键"),TEXT("左手 Y"),TEXT("左手 X"),TEXT("右手 B"),TEXT("右手 A"),TEXT("左手菜单键")};
		const TCHAR* XRHelp[]={TEXT("前推后退前进，左右拨动换索"),TEXT("左右交替拉索；看准节奏再换手"),TEXT("向前扑越障碍，消耗握力"),TEXT("按住低伏，松开后起身"),TEXT("包扎；首页按此键打开操作指南"),TEXT("首页确认开始；任务中校正朝向"),TEXT("投掷手榴弹"),TEXT("首页查看地图，任务中开关地图")};
		for (int32 I=0;I<UE_ARRAY_COUNT(XRKeys);++I)
		{
			const float RowY=T+126.f+I*38.f;
			Box(L+48.f,RowY-16.f,PanelW-96.f,32.f,I%2==0 ? FLinearColor(.82f,.74f,.56f,.055f) : FLinearColor(.82f,.74f,.56f,.025f),1);
			const TCHAR* KeyLabel=S.bXR ? XRKeys[I] : DesktopKeys[I];
			Key(L+63.f,RowY,KeyLabel,S.bXR ? 116.f : 78.f);
			Text(L+(S.bXR ? 202.f : 168.f),RowY,S.bXR ? XRHelp[I] : DesktopHelp[I],13.f,Paper);
		}
		Text(CX,T+PanelH-29.f,S.bXR ? TEXT("右手 B 返回    第四段：右手握把拔枪，右扳机射击") : TEXT("回车 / 点击返回"),12.f,Brass,.5f);
	}

	void FrontEnd()
	{
		if (!OwnerHud) return;
		if (OwnerHud->GetFrontEndPage()==ELudingFrontEndPage::Title) IntroPage();
		else if (OwnerHud->GetFrontEndPage()==ELudingFrontEndPage::BattleMap) BattleMapPage();
		else if (OwnerHud->GetFrontEndPage()==ELudingFrontEndPage::Guide) GuidePage();
	}
	void Modal()
	{
		const bool OnDeck=S.CurrentStage>=4;
		const float H=S.bGuide ? (OnDeck ? 340 : 368) : 292;
		const float W=558,Left=CX-W/2,Top=CY-H/2;
		const auto Accent=S.bDead ? Warning : Brass;
		Box(0,0,Width,Height,FLinearColor(.002f,.009f,.013f,.6f));
		Box(Left,Top,W,H,FLinearColor(.009f,.022f,.029f,.96f));
		Box(Left,Top,W,3,Accent,1);
		Text(Left+28,Top+32,TEXT("铁索   /   1935"),12,Accent);
		Text(Left+W-28,Top+32,Clock(S.ElapsedBattleSeconds),13,Muted,1);
		Text(CX,Top+78,S.bGuide ? TEXT("暂停") : S.bVictory ? TEXT("夺桥成功") : TEXT("突击受挫"),24,Paper,.5f);
		if (S.bGuide)
		{
			const TCHAR* Keys[]={TEXT("W / S"),TEXT("A / D"),TEXT("Q / E"),TEXT("C"),TEXT("空格"),TEXT("H"),TEXT("V")};
			const TCHAR* Help[]={TEXT("前进或后退"),TEXT("移到相邻铁索，可连续输入两步"),TEXT("交替拉索，白线进入绿色区间时换手"),TEXT("按住低伏，松开起身"),TEXT("消耗 25 点握力向前扑 1.45 米"),TEXT("包扎，受伤中断会保留绷带"),TEXT("切换第一人称与全身视角")};
			const TCHAR* DeckKeys[]={TEXT("W / S"),TEXT("A / D"),TEXT("鼠标"),TEXT("空格"),TEXT("H"),TEXT("V")};
			const TCHAR* DeckHelp[]={TEXT("沿视线方向前进或后退"),TEXT("在桥板上左右移动"),TEXT("转身与观察"),TEXT("跳跃"),TEXT("原地包扎，倒下才会中断"),TEXT("切换第一人称与全身视角")};
			static_assert(UE_ARRAY_COUNT(DeckKeys)==UE_ARRAY_COUNT(DeckHelp));
			static_assert(UE_ARRAY_COUNT(Keys)==UE_ARRAY_COUNT(Help));
			const int Count=OnDeck ? UE_ARRAY_COUNT(DeckKeys) : UE_ARRAY_COUNT(Keys);
			for (int I=0;I<Count;++I)
			{
				const float Mid=Top+122+I*28;
				Key(Left+65,Mid,OnDeck ? DeckKeys[I] : Keys[I],72);
				Text(Left+161,Mid,OnDeck ? DeckHelp[I] : Help[I],12.5f);
			}
			Text(CX,Top+H-33,TEXT("按 P 继续"),13,Brass,.5f);
		}
		else
		{
			Text(CX,Top+121,S.bVictory ? S.TacticalRank : FString::Printf(TEXT("从 %.1f 米检查点继续"),S.CheckpointMeters),14,Accent,.5f);
			Box(Left+46,Top+149,W-92,1,Line,1);
			Text(CX,Top+176,FString::Printf(TEXT("推进 %.1f 米      最长交替 %d 次      重试 %d 次"),S.ProgressMeters,S.BestRun,S.Retries),12,Paper,.5f);
			if (S.bVictory)
				Text(CX,Top+207,FString::Printf(TEXT("%s     %.1f 秒"),S.bNewBest ? TEXT("本次游戏最快纪录") : TEXT("本次游戏最佳"),S.BestSeconds),12,Sea,.5f);
			else Text(CX,Top+207,TEXT("继续后有 3 秒缓冲时间"),11.5f,Muted,.5f);
			const TCHAR* Retry=S.bXR ? (S.bVictory ? TEXT("按 B 重新出发") : TEXT("按 B 继续")) :
				(S.bVictory ? TEXT("按回车重新出发") : TEXT("回车  继续       0  重新出发"));
			Text(CX,Top+253,Retry,13,Accent,.5f);
		}
	}
public:
	FDisplay(const FGeometry& Geo,FSlateWindowElementList& Elements,int32 InLayer,const FLudingHUDSnapshot& Snap,const FSlateFontInfo& Font,ALudingHUD* HUD=nullptr)
		:G(Geo),Out(Elements),S(Snap),OwnerHud(HUD),Measure(*FSlateApplication::Get().GetRenderer()->GetFontMeasureService()),Face(Font),Layer(InLayer)
	{
		const FVector2f Dim=G.GetLocalSize();
		Scale=FMath::Max(.05f,FMath::Min(Dim.X/1280.f,Dim.Y/710.f));
		Width=Dim.X/Scale; Height=Dim.Y/Scale;
		CX=Width*.5f; CY=Height*.5f;
		X=FMath::Max(S.bXR ? 127.f : 24.f,CX-(S.bXR ? 517.f : 767.f));
		Y=S.bXR ? FMath::Max(81.f,CY-301.f) : 21.f;
		Right=Width-X; Base=Height-Y;
	}
	int32 Draw()
	{
		if (OwnerHud && OwnerHud->IsFrontEndVisible())
		{
			FrontEnd();
			return Layer+5;
		}
		if (S.bGuide || S.bVictory || S.bDead) Modal();
		else
		{
			if (!S.bXR) Vignette();
			Route();
			if (!S.bBandaging) Rails();
			Guidance(); Vitals(); Tempo(); Status();
		}
		return Layer+4;
	}
};
}

class SLudingTacticalSlateWidget : public SLeafWidget
{
	TWeakObjectPtr<UWorld> WorldPtr;
	TWeakObjectPtr<ALudingHUD> HudPtr;
	FSlateFontInfo Font;
	bool bPanel=false;
public:
	SLATE_BEGIN_ARGS(SLudingTacticalSlateWidget) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&,UWorld* World,ALudingHUD* HUD,bool Panel=false)
	{
		bPanel=Panel;
		WorldPtr=World;
		HudPtr=HUD;
		Font=BridgeUI::InterfaceFont();
		SetCanTick(false);
		SetVisibility(HUD && HUD->IsFrontEndVisible() ? EVisibility::Visible : EVisibility::HitTestInvisible);
		ForceVolatile(true);
	}
	virtual FVector2D ComputeDesiredSize(float) const override {return FVector2D::ZeroVector;}
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& Event) override
	{
		if (HudPtr.IsValid() && Event.GetEffectingButton()==EKeys::LeftMouseButton &&
			HudPtr->HandleFrontEndPointer(G.AbsoluteToLocal(Event.GetScreenSpacePosition()),G.GetLocalSize()))
			return FReply::Handled();
		return FReply::Unhandled();
	}
	virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& Event) override
	{
		if (!HudPtr.IsValid() || !HudPtr->IsFrontEndVisible()) return FReply::Unhandled();
		const FKey Key=Event.GetKey();
		if ((Key==EKeys::Enter || Key==EKeys::SpaceBar) && HudPtr->GetFrontEndPage()==ELudingFrontEndPage::Title)
		{
			HudPtr->StartMissionFromMenu();
			return FReply::Handled();
		}
		if (Key==EKeys::M)
		{
			HudPtr->ToggleBattleMap();
			return FReply::Handled();
		}
		if (Key==EKeys::G && HudPtr->GetFrontEndPage()==ELudingFrontEndPage::Title)
		{
			HudPtr->ShowGuideFromMenu();
			return FReply::Handled();
		}
		if (Key==EKeys::Escape || Key==EKeys::Enter || Key==EKeys::SpaceBar)
		{
			HudPtr->ActivateFrontEndPrimary();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
	virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
	{
		if (HudPtr.IsValid() && HudPtr->IsFrontEndVisible())
		{
			FLudingHUDSnapshot FrontEndState;
			if (WorldPtr.IsValid())
				if (const auto* Hero=Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(WorldPtr.Get(),0)))
					FrontEndState=Hero->GetHUDState();
			FrontEndState.bXR=FrontEndState.bXR || UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
			return BridgeUI::FDisplay(G,Out,Layer,FrontEndState,Font,HudPtr.Get()).Draw();
		}
		if (WorldPtr.IsValid())
		{
			if (const auto* Hero=Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(WorldPtr.Get(),0)))
			{
				const FLudingHUDSnapshot& State=Hero->GetHUDState();
#if WITH_EDITOR
				if (bPanel && !State.bXR)
				{
					auto Preview=State;
					Preview.bXR=true;
					Preview.ObjectiveText=TEXT("左摇杆移动    握住左手柄交替拉索");
					return BridgeUI::FDisplay(G,Out,Layer,Preview,Font).Draw();
				}
#endif
				return BridgeUI::FDisplay(G,Out,Layer,State,Font).Draw();
			}
		}
		return Layer;
	}
};

#if WITH_EDITOR
static TAutoConsoleVariable<int32> BridgeReadoutPreview(TEXT("Bridge.Test.Readout"),0,
	TEXT("PIE only. Render the headset UI to a texture without enabling XR motion."));
#endif

void ALudingHUD::ReleasePanel()
{
	if (PanelLayer)
	{
		PanelLayer->SetVisibility(false);
		PanelLayer->DestroyComponent();
		PanelLayer=nullptr;
	}
	PanelWidget.Reset();
	if (PanelRenderer)
	{
		BeginCleanup(PanelRenderer);
		PanelRenderer=nullptr;
	}
	Readout=nullptr;
	RedrawIn=0;
	if (ViewportContainer) ViewportContainer->SetVisibility(EVisibility::HitTestInvisible);
}

ALudingHUD::ALudingHUD()
{
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.bTickEvenWhenPaused=true;
}

void ALudingHUD::ApplyFrontEndInputMode()
{
	if (SlateOverlay)
		SlateOverlay->SetVisibility(IsFrontEndVisible() ? EVisibility::Visible : EVisibility::HitTestInvisible);
	APlayerController* PC=GetOwningPlayerController();
	if (!PC) return;
	if (IsFrontEndVisible())
	{
		const auto* Hero=Cast<ALudingHeroPawn>(PC->GetPawn());
		if (Hero && Hero->GetHUDState().bXR)
		{
			PC->bShowMouseCursor=false;
			FInputModeGameOnly Mode;
			PC->SetInputMode(Mode);
		}
		else
		{
			PC->bShowMouseCursor=true;
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
			if (SlateOverlay && FSlateApplication::IsInitialized())
				FSlateApplication::Get().SetKeyboardFocus(SlateOverlay.ToSharedRef(),EFocusCause::SetDirectly);
		}
	}
	else
	{
		PC->bShowMouseCursor=false;
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
	}
}

void ALudingHUD::StartMissionFromMenu()
{
	if (bMissionStarted) return;
	bMissionStarted=true;
	FrontEndPage=ELudingFrontEndPage::None;
	UGameplayStatics::SetGamePaused(this,false);
	ApplyFrontEndInputMode();
}

void ALudingHUD::ReturnFromFrontEndModal()
{
	if (bMissionStarted)
	{
		FrontEndPage=ELudingFrontEndPage::None;
		UGameplayStatics::SetGamePaused(this,false);
	}
	else
	{
		FrontEndPage=ELudingFrontEndPage::Title;
	}
	ApplyFrontEndInputMode();
}

void ALudingHUD::ActivateFrontEndPrimary()
{
	if (!IsFrontEndVisible()) return;
	if (FrontEndPage==ELudingFrontEndPage::Title) StartMissionFromMenu();
	else ReturnFromFrontEndModal();
}

void ALudingHUD::ToggleBattleMap()
{
	if (FrontEndPage==ELudingFrontEndPage::BattleMap)
	{
		ReturnFromFrontEndModal();
		return;
	}
	if (bMissionStarted) UGameplayStatics::SetGamePaused(this,true);
	FrontEndPage=ELudingFrontEndPage::BattleMap;
	ApplyFrontEndInputMode();
}

void ALudingHUD::ShowGuideFromMenu()
{
	if (bMissionStarted) return;
	FrontEndPage=FrontEndPage==ELudingFrontEndPage::Guide ? ELudingFrontEndPage::Title : ELudingFrontEndPage::Guide;
	ApplyFrontEndInputMode();
}

bool ALudingHUD::HandleFrontEndPointer(const FVector2D& LocalPosition,const FVector2D& WidgetSize)
{
	if (!IsFrontEndVisible()) return false;
	const float Scale=FMath::Max(.05f,FMath::Min(WidgetSize.X/1280.f,WidgetSize.Y/710.f));
	const float W=WidgetSize.X/Scale,H=WidgetSize.Y/Scale;
	const float X=LocalPosition.X/Scale,Y=LocalPosition.Y/Scale;
	if (FrontEndPage==ELudingFrontEndPage::Title)
	{
		const float MenuX=W*.248f,MenuY=H*.497f,MenuW=FMath::Min(W*.34f,H*.60f);
		if (FMath::Abs(X-MenuX)<MenuW*.40f && FMath::Abs(Y-(MenuY+153.f))<46.f)
		{
			StartMissionFromMenu();
			return true;
		}
		if (FMath::Abs(X-(MenuX+MenuW*.115f))<MenuW*.14f && FMath::Abs(Y-(MenuY+237.f))<28.f)
		{
			ToggleBattleMap();
			return true;
		}
		if (FMath::Abs(X-(MenuX-MenuW*.115f))<MenuW*.14f && FMath::Abs(Y-(MenuY+237.f))<28.f)
		{
			ShowGuideFromMenu();
			return true;
		}
		return false;
	}
	const float PanelW=FrontEndPage==ELudingFrontEndPage::BattleMap ? FMath::Min(970.f,W-48.f) : FMath::Min(700.f,W-48.f);
	const float PanelH=FrontEndPage==ELudingFrontEndPage::BattleMap ? FMath::Min(574.f,H-34.f) : FMath::Min(548.f,H-34.f);
	const float L=(W-PanelW)*.5f,T=(H-PanelH)*.5f;
	const bool bInside=X>=L && X<=L+PanelW && Y>=T && Y<=T+PanelH;
	const bool bReturnButton=bInside && FMath::Abs(X-W*.5f)<155.f && Y>=T+PanelH-62.f;
	const bool bCloseButton=bInside && X>=L+PanelW-58.f && Y<=T+56.f;
	if (bReturnButton || bCloseButton || !bInside)
	{
		if (FrontEndPage==ELudingFrontEndPage::BattleMap) ToggleBattleMap();
		else ReturnFromFrontEndModal();
		return true;
	}
	return true;
}

void ALudingHUD::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!SlateOverlay || !GEngine) return;
	if (IsFrontEndVisible())
	{
		const auto* Hero=Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(this,0));
		const auto* PC=GetOwningPlayerController();
		if (PC && (!Hero || !Hero->GetHUDState().bXR) && !PC->bShowMouseCursor) ApplyFrontEndInputMode();
	}
	const auto* Hero=Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(this,0));
	const auto& Device=GEngine->StereoRenderingDevice;
	const bool Active=Hero && (IsFrontEndVisible() || Hero->GetHUDState().bXR) && Device.IsValid() &&
		Device->IsStereoEnabled() && Device->GetStereoLayers()!=nullptr;
	bool Preview=false;
#if WITH_EDITOR
	Preview=GetWorld()->WorldType==EWorldType::PIE && BridgeReadoutPreview.GetValueOnGameThread()!=0;
#endif
	if ((!Active && !Preview) || !Hero)
	{
		if (PanelRenderer) ReleasePanel();
		return;
	}
	const FVector2D Pixels(1536,864);
	if (!PanelRenderer)
	{
		Readout=FWidgetRenderer::CreateTargetFor(Pixels,TF_Bilinear,true);
		if (!Readout) return;
		SAssignNew(PanelWidget, SLudingTacticalSlateWidget, GetWorld(), this, true);
		PanelRenderer=new FWidgetRenderer(true,true);
		PanelLayer=NewObject<UBridgeReadoutLayer>(this);
		const float Unit=GetWorld()->GetWorldSettings()->WorldToMeters;
		// Face locked in tracking space. A single RGBA texture is shared
		// between the eyes. The hardware compositor reprojects the quad.
		PanelLayer->SetRelativeLocation(FVector(1.60f*Unit,0,0));
		PanelLayer->SetQuadSize(FVector2D(1.92f*Unit,1.08f*Unit));
		PanelLayer->SetPriority(10);
		PanelLayer->bLiveTexture=false;
		PanelLayer->SetTexture(Readout);
		PanelLayer->RegisterComponent();
	}
	if (ViewportContainer)
		ViewportContainer->SetVisibility(Active && PanelLayer->Presented() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	RedrawIn-=DeltaTime;
	if (RedrawIn<=0.f)
	{
		PanelRenderer->DrawWidget(Readout.Get(),PanelWidget.ToSharedRef(),Pixels,DeltaTime);
		PanelLayer->MarkTextureForUpdate();
		RedrawIn=FMath::Max(0.f,RedrawIn+1.f/30.f);
	}
}

void ALudingHUD::BeginPlay()
{
	Super::BeginPlay();
	MenuBackdrop=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_CrossingMenu.T_CrossingMenu"));
	TitleArtwork=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_BridgeTitle.T_BridgeTitle"));
	StartButtonArtwork=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_BrushButton.T_BrushButton"));
	BattleMapArtwork=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/T_BattleMap.T_BattleMap"));

	if (UGameViewportClient* View = GetWorld()->GetGameViewport())
	{
		SAssignNew(SlateOverlay, SLudingTacticalSlateWidget, GetWorld(), this);
		ViewportContainer = SNew(SWeakWidget).PossiblyNullContent(SlateOverlay.ToSharedRef());
		View->AddViewportWidgetContent(ViewportContainer.ToSharedRef(), 10);
	}
	if (UGameViewportClient* View = GetWorld()->GetGameViewport(); View && !bMissionStarted)
		UGameplayStatics::SetGamePaused(this,true);
	ApplyFrontEndInputMode();
}

void ALudingHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleasePanel();
	if (UGameViewportClient* View = GetWorld()->GetGameViewport(); View && ViewportContainer.IsValid())
	{
		View->RemoveViewportWidgetContent(ViewportContainer.ToSharedRef());
	}
	ViewportContainer.Reset();
	SlateOverlay.Reset();
	Super::EndPlay(EndPlayReason);
}

void ALudingHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas) return;
	ALudingHeroPawn* Hero = Cast<ALudingHeroPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero) return;

	const FLudingHUDSnapshot& S = Hero->GetHUDState();
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;

	if (S.bDead || S.bVictory || S.bGuide) return;

	// 3. 准星与命中反馈叉号 (Hit-Marker)
	if (S.bWeaponDrawn)
	{
		const float G = S.AimSpreadPx;
		const float L = 9.0f;
		const FLinearColor RetCol = S.bAimingADS ? FLinearColor(0.45f, 1.0f, 0.62f, 0.92f) : FLinearColor(0.92f, 0.95f, 0.98f, 0.82f);
		DrawLine(CX - G - L, CY, CX - G, CY, RetCol, 1.8f);
		DrawLine(CX + G, CY, CX + G + L, CY, RetCol, 1.8f);
		DrawLine(CX, CY - G - L, CX, CY - G, RetCol, 1.8f);
		DrawLine(CX, CY + G, CX, CY + G + L, RetCol, 1.8f);
		DrawRect(RetCol, CX - 1.5f, CY - 1.5f, 3.0f, 3.0f);
	}
	else
	{
		// 攀爬中心微点防晕动锚点
		DrawRect(FLinearColor(0.85f, 0.90f, 0.94f, 0.55f), CX - 2.0f, CY - 2.0f, 4.0f, 4.0f);
	}

	if (S.HitMarkerAlpha > 0.02f)
	{
		const FLinearColor HitCol = S.bLastHitHeadshot
			? FLinearColor(1.0f, 0.84f, 0.15f, S.HitMarkerAlpha)
			: FLinearColor(1.0f, 1.0f, 1.0f, S.HitMarkerAlpha);
		const float D0 = 6.0f, D1 = S.bLastHitHeadshot ? 18.0f : 14.0f;
		const float Thick = S.bLastHitHeadshot ? 2.8f : 2.0f;
		DrawLine(CX - D1, CY - D1, CX - D0, CY - D0, HitCol, Thick);
		DrawLine(CX + D0, CY - D0, CX + D1, CY - D1, HitCol, Thick);
		DrawLine(CX - D1, CY + D1, CX - D0, CY + D0, HitCol, Thick);
		DrawLine(CX + D0, CY + D0, CX + D1, CY + D1, HitCol, Thick);
	}
}
