#include "Item/PickupBase.h"

#include "Combat/MeshBurst.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

APickupBase::APickupBase()
{
	// 둥둥 뜨기와 자석 때문에 Tick한다 (아이템은 몇 개 안 되므로 비용이 작다)
	PrimaryActorTick.bCanEverTick = true;

	// Pawn과만 겹침을 감지한다. 다른 것과는 충돌하지 않으므로 탄이나 공격 판정에 걸리지 않는다.
	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(60.f);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	RootComponent = Trigger;

	FloatRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FloatRoot"));
	FloatRoot->SetupAttachment(Trigger);

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(FloatRoot);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemMesh->SetGenerateOverlapEvents(false);
	ItemMesh->SetCanEverAffectNavigation(false);

	OutlineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OutlineMesh"));
	OutlineMesh->SetupAttachment(FloatRoot);
	OutlineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OutlineMesh->SetGenerateOverlapEvents(false);
	OutlineMesh->SetCanEverAffectNavigation(false);
	OutlineMesh->SetCastShadow(false);

	Rotator = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Rotator"));
	Rotator->RotationRate = FRotator(0.f, 90.f, 0.f);
	// 회전은 메시 쪽만 돌린다(트리거가 돌 필요는 없다)
	Rotator->SetUpdatedComponent(FloatRoot);

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnTriggerOverlap);
}

void APickupBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SyncOutline();
}

void APickupBase::BeginPlay()
{
	Super::BeginPlay();
	SyncOutline();
	if (Lifetime > 0.f)
	{
		SetLifeSpan(Lifetime);
	}
}

void APickupBase::SyncOutline()
{
	UStaticMesh* Mesh = ItemMesh ? ItemMesh->GetStaticMesh() : nullptr;
	OutlineMesh->SetStaticMesh(Mesh);
	OutlineMesh->SetVisibility(Mesh != nullptr && OutlineMaterial != nullptr);
	if (!Mesh || !OutlineMaterial)
	{
		return;
	}
	// 메시 피벗(가운데)을 기준으로 조금 크게. 위치·회전은 ItemMesh와 같게.
	OutlineMesh->SetRelativeTransform(FTransform(ItemMesh->GetRelativeRotation(), ItemMesh->GetRelativeLocation(),
		ItemMesh->GetRelativeScale3D() * OutlineScale));
	for (int32 Index = 0; Index < OutlineMesh->GetNumMaterials(); ++Index)
	{
		OutlineMesh->SetMaterial(Index, OutlineMaterial);
	}
}

void APickupBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdatePickup(DeltaSeconds);
}

void APickupBase::UpdatePickup(float DeltaSeconds)
{
	// 둥둥: 메시만 위아래로 (트리거 위치는 그대로)
	BobTime += DeltaSeconds;
	FloatRoot->SetRelativeLocation(FVector(0.f, 0.f, BobHeight * FMath::Sin(BobTime * 2.f * PI / BobPeriod)));

	// 주변 이펙트(불타는 탄약의 불씨 등): 일정 간격으로 아이템 위치에서 위로 뿜는다
	if (AmbientEffectClass)
	{
		AmbientEffectTimer -= DeltaSeconds;
		if (AmbientEffectTimer <= 0.f)
		{
			AmbientEffectTimer = AmbientEffectInterval;
			AMeshBurst::SpawnBurst(GetWorld(), AmbientEffectClass, ItemMesh->GetComponentLocation(), FVector::UpVector);
		}
	}

	// 자석: 받을 수 있는 플레이어가 가까우면 점점 빨라지며 다가간다
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	bPulled = false;
	if (!Player || !CanApplyTo(Player))
	{
		MagnetSpeed = 0.f;
		return;
	}
	const FVector ToPlayer = (Player->GetActorLocation() - GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	const float Distance = ToPlayer.Size();
	if (Distance <= CollectDistance)
	{
		TryPickup(Player);
		return;
	}
	if (Distance > MagnetRadius && MagnetSpeed <= 0.f)
	{
		return;
	}
	// 한 번 끌리기 시작하면 플레이어가 조금 멀어져도 놓치지 않는다
	bPulled = true;
	MagnetSpeed = FMath::Max(MagnetSpeed, MagnetStartSpeed) + MagnetAcceleration * DeltaSeconds;
	const float Step = FMath::Min(Distance, MagnetSpeed * DeltaSeconds);
	SetActorLocation(GetActorLocation() + ToPlayer / Distance * Step);
}

bool APickupBase::TryPickup(AActor* Other)
{
	APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || !Pawn->IsPlayerControlled() || !CanApplyTo(Pawn))
	{
		return false;
	}
	if (!ApplyTo(Pawn))
	{
		return false;
	}
	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	ReceivePickedUp(Other);
	Destroy();
	return true;
}

void APickupBase::OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (TryPickup(OtherActor))
	{
		return;
	}

	// 폰이 올라왔는데 못 주웠다면 올라와 있는 동안 다시 확인한다.
	// "플레이어가 조종하는 폰"인지는 여기서 보지 않는다. 겹침은 빙의보다 먼저 일어날 수 있기 때문이다.
	// (예: 아이템 위에서 플레이어가 스폰되면, 겹침 순간에는 아직 컨트롤러가 없다 → PIE에서 실제로 겪음)
	if (Cast<APawn>(OtherActor) && !GetWorldTimerManager().IsTimerActive(RecheckTimer))
	{
		GetWorldTimerManager().SetTimer(RecheckTimer, this, &ThisClass::RecheckOverlaps, 0.25f, true);
	}
}

void APickupBase::RecheckOverlaps()
{
	TArray<AActor*> Overlapping;
	Trigger->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (TryPickup(Actor))
		{
			return; // 주웠으면 파괴되므로 더 할 일이 없다
		}
	}
	if (Overlapping.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(RecheckTimer);
	}
}
