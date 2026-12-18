#pragma once

#include "CoreMinimal.h"
#include "BridgeTraverse.h"

UENUM(BlueprintType)
enum class ELudingEnemyRole : uint8
{
	MachineGunner,
	Rifleman,
	TorchIgnitor,
	ExplosiveOilDrum
};

struct FLudingChainMath
{
	static constexpr float BridgeSpanCm = 10160.0f;   // 101.6m
	static constexpr float CatenaryACm  = 52680.0f;   // 严格匹配 chain_layout.json 实测悬链参数 a=526.8m（全桥 0..101.6m 零高度偏差！）
	static constexpr int32 NumBottomChains = 9;       // 0..8 (显示为 1..9 号底索)
	static constexpr float ChainSpacingCm = 35.0f;    // 0.35m 间距

	static float GetChainYCm(int32 ChainIdx)
	{
		const int32 Clamped = FMath::Clamp(ChainIdx, 0, NumBottomChains - 1);
		return (-140.0f + Clamped * ChainSpacingCm);
	}

	static float GetBaseCatenaryZCm(float XCm)
	{
		const float Half = BridgeSpanCm * 0.5f;
		const float ClampedX = FMath::Clamp(XCm, 0.0f, BridgeSpanCm);
		const float SagMax = CatenaryACm * (FMath::Cosh(Half / CatenaryACm) - 1.0f);
		const float SagHere = CatenaryACm * (FMath::Cosh((ClampedX - Half) / CatenaryACm) - 1.0f);
		return -(SagMax - SagHere);
	}

	static float GetSlopePitchDeg(float XCm)
	{
		const float Z0 = GetBaseCatenaryZCm(XCm - 25.0f);
		const float Z1 = GetBaseCatenaryZCm(XCm + 25.0f);
		return FMath::RadiansToDegrees(FMath::Atan2(Z1 - Z0, 50.0f));
	}

	static bool IsInBrokenGap(int32 ChainIdx, float XCm)
	{
		// 严格对齐 chain_layout.json 中 4号/5号底索 (索引 3, 4) 的 65.90m ~ 69.42m 真实三维断索缺口！
		return FBridgeTraverse::Missing(ChainIdx,XCm);
	}

	static bool IsHotBurningChain(int32 ChainIdx, float XCm, bool bTorchBearerAlive)
	{
		if (!bTorchBearerAlive)
		{
			return false;
		}
		// 76m ~ 89m 东桥头火障区：部分铁索被敌军煤油烧红（索引 1, 4, 7 即 2/5/8 号索），抓握会灼伤手掌
		return (XCm >= 7600.0f && XCm <= 8900.0f) && (ChainIdx == 1 || ChainIdx == 4 || ChainIdx == 7);
	}

	static float GetDynamicSwayYCm(float XCm, float TimeSec, float ExtraImpulse = 0.0f)
	{
		const float MidFactor = FMath::Sin(FMath::Clamp(XCm / BridgeSpanCm, 0.0f, 1.0f) * PI);
		return MidFactor * (FMath::Sin(TimeSec * 1.45f + XCm * 0.0008f) * 9.5f + FMath::Cos(TimeSec * 2.7f) * (3.0f + ExtraImpulse));
	}

	static float GetDynamicSwayZCm(float XCm, float TimeSec, float PullBounce = 0.0f)
	{
		const float MidFactor = FMath::Sin(FMath::Clamp(XCm / BridgeSpanCm, 0.0f, 1.0f) * PI);
		return MidFactor * (FMath::Cos(TimeSec * 1.85f + XCm * 0.0012f) * 4.5f - PullBounce * 6.0f);
	}
};
