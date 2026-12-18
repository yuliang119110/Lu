#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Components/StereoLayerComponent.h"
#include "LudingHUD.generated.h"

class SLudingTacticalSlateWidget;
class FWidgetRenderer;
class UTextureRenderTarget2D;
class UTexture2D;

enum class ELudingFrontEndPage : uint8
{
	None,
	Title,
	Guide,
	BattleMap
};

UCLASS(Transient)
class UBridgeReadoutLayer final : public UStereoLayerComponent
{
	GENERATED_BODY()
public:
	bool Presented() const { return LayerId!=0; }
};

UCLASS()
class LUDINGBRIDGE1935_API ALudingHUD : public AHUD
{
	GENERATED_BODY()

public:
	ALudingHUD();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;
	virtual void Tick(float DeltaTime) override;

	ELudingFrontEndPage GetFrontEndPage() const { return FrontEndPage; }
	bool IsFrontEndVisible() const { return FrontEndPage != ELudingFrontEndPage::None; }
	bool HasMissionStarted() const { return bMissionStarted; }
	void StartMissionFromMenu();
	void ActivateFrontEndPrimary();
	void ToggleBattleMap();
	void ShowGuideFromMenu();
	bool HandleFrontEndPointer(const FVector2D& LocalPosition, const FVector2D& WidgetSize);

	UTexture2D* GetMenuBackdrop() const { return MenuBackdrop; }
	UTexture2D* GetTitleArtwork() const { return TitleArtwork; }
	UTexture2D* GetStartButtonArtwork() const { return StartButtonArtwork; }
	UTexture2D* GetBattleMapArtwork() const { return BattleMapArtwork; }

private:
	ELudingFrontEndPage FrontEndPage = ELudingFrontEndPage::Title;
	bool bMissionStarted = false;
	void ApplyFrontEndInputMode();
	void ReturnFromFrontEndModal();
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MenuBackdrop;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> TitleArtwork;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> StartButtonArtwork;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BattleMapArtwork;

	TSharedPtr<SLudingTacticalSlateWidget> SlateOverlay;
	TSharedPtr<SWidget> ViewportContainer;
	// The desktop keeps its regular viewport widget. The face-locked quad
	// and its renderer exist only while the runtime is presenting in stereo.
	TSharedPtr<SLudingTacticalSlateWidget> PanelWidget;
	FWidgetRenderer* PanelRenderer=nullptr;
	UPROPERTY(VisibleInstanceOnly,Transient,Category="Bridge")
	TObjectPtr<UTextureRenderTarget2D> Readout;
	UPROPERTY(Transient)
	TObjectPtr<UBridgeReadoutLayer> PanelLayer;
	float RedrawIn=0.f;
	void ReleasePanel();
};
