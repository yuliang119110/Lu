#include "LudingGameMode.h"
#include "LudingHeroPawn.h"
#include "LudingHUD.h"
#include "LudingEnemyActor.h"
#include "LudingComradeActor.h"
#include "LudingTypes.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"

ALudingGameMode::ALudingGameMode()
{
	DefaultPawnClass = ALudingHeroPawn::StaticClass();
	HUDClass = ALudingHUD::StaticClass();
}

void ALudingGameMode::BeginPlay()
{
	Super::BeginPlay();
	SpawnBattlefieldActors();
}

void ALudingGameMode::SpawnBattlefieldActors()
{
	UWorld* World = GetWorld();
	if (!World) return;

	// 防止关卡内已有预设实例时重复刷怪
	int32 ExistingEnemies = 0;
	for (TActorIterator<ALudingEnemyActor> It(World); It; ++It) { ExistingEnemies++; }
	if (ExistingEnemies == 0)
	{
		struct FEnemySpec
		{
			ELudingEnemyRole Role;
			const TCHAR* Name;
			FVector Loc;
			int32 ChainPref;
			int32 Reserves;
		};

		// 东桥头 (X = 10160cm) 主碉堡两侧沙袋机枪暗堡、正门重火力点、女墙步枪手、桥头纵火兵及 2 个可射击引爆的煤油桶！
		const FEnemySpec Specs[] = {
			{ ELudingEnemyRole::MachineGunner,    TEXT("东桥头左翼沙袋堡 ZB-26 机枪手"), FVector(10080.0f, -265.0f, 12.0f), 2, 1 },
			{ ELudingEnemyRole::MachineGunner,    TEXT("城门主暗堡核心 ZB-26 机枪手"),   FVector(10190.0f,   15.0f, 14.0f), 4, 1 },
			{ ELudingEnemyRole::MachineGunner,    TEXT("东桥头右翼沙袋堡 ZB-26 机枪手"), FVector(10080.0f,  265.0f, 12.0f), 6, 1 },
			{ ELudingEnemyRole::TorchIgnitor,     TEXT("东桥头泼煤油纵火兵"),           FVector(9680.0f,   -95.0f,  6.0f), 3, 0 },
			{ ELudingEnemyRole::Rifleman,         TEXT("城楼二层左垛口狙击步枪手"),     FVector(10310.0f, -210.0f, 385.0f), 1, 0 },
			{ ELudingEnemyRole::Rifleman,         TEXT("城楼二层右垛口狙击步枪手"),     FVector(10310.0f,  210.0f, 385.0f), 7, 0 },
			{ ELudingEnemyRole::ExplosiveOilDrum, TEXT("左翼机枪堡煤油桶"),             FVector(10010.0f, -195.0f, 10.0f), 2, 0 },
			{ ELudingEnemyRole::ExplosiveOilDrum, TEXT("右翼机枪堡煤油桶"),             FVector(10010.0f,  195.0f, 10.0f), 6, 0 },
		};

		for (const FEnemySpec& S : Specs)
		{
			if (ALudingEnemyActor* E = World->SpawnActor<ALudingEnemyActor>(S.Loc, FRotator::ZeroRotator))
			{
				E->ConfigureEnemy(S.Role, S.Name, S.ChainPref, S.Reserves);
			}
		}
	}

	// 生成 5 名并肩攀爬与掩护的红四团二十二勇士战友（严格避开玩家初始 5 号索，分布在 2/3/6/8/9 号索）
	int32 ExistingComrades = 0;
	for (TActorIterator<ALudingComradeActor> It(World); It; ++It) { ExistingComrades++; }
	if (ExistingComrades == 0)
	{
		struct FComradeSpec
		{
			const TCHAR* Name;
			int32 ChainIdx;
			float StartX;
			bool bCmd;
			bool bCover;
			bool bGap;
		};
		const FComradeSpec CSpecs[] = {
			{ TEXT("二连连长·廖大珠"), 1,  587.0f, true,  false, false },
			{ TEXT("右翼突击尖兵"),     2,  765.0f, false, false, false },
			{ TEXT("断口突击先锋"),     5,  680.0f, false, false, true  },
			{ TEXT("左翼火力掩护手"),   7,  575.0f, false, true,  false },
			{ TEXT("左翼跟进勇士"),     8,  285.0f, false, false, false },
		};
		for (const FComradeSpec& C : CSpecs)
		{
			const float Z = FLudingChainMath::GetBaseCatenaryZCm(C.StartX);
			if (ALudingComradeActor* Ally = World->SpawnActor<ALudingComradeActor>(FVector(C.StartX, FLudingChainMath::GetChainYCm(C.ChainIdx), Z), FRotator::ZeroRotator))
			{
				Ally->ConfigureComrade(C.Name, C.ChainIdx, C.StartX, C.bCmd, C.bCover, C.bGap);
			}
		}
	}

	// 东桥头城门胜利红旗（夺桥成功瞬间升起显形）
	if (UStaticMesh* FlagSM = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, TEXT("/Game/Art/Props/SM_RedArmyFlag.SM_RedArmyFlag"))))
	{
		if (AStaticMeshActor* FlagAct = World->SpawnActor<AStaticMeshActor>(FVector(10260.0f, 0.0f, 12.0f), FRotator(0.0f, 180.0f, 0.0f)))
		{
			FlagAct->GetStaticMeshComponent()->SetStaticMesh(FlagSM);
			FlagAct->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			if (UMaterialInterface* RedMat = Cast<UMaterialInterface>(StaticLoadObject(UMaterialInterface::StaticClass(), nullptr, TEXT("/Game/Materials/MI_RedFlagCloth.MI_RedFlagCloth"))))
			{
				FlagAct->GetStaticMeshComponent()->SetMaterial(1, RedMat);
			}
			FlagAct->Tags.Add(TEXT("VictoryRedFlag"));
			FlagAct->SetActorHiddenInGame(true);
		}
	}
}
