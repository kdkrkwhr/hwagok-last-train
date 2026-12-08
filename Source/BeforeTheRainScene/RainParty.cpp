#include "RainParty.h"
#include "RainActionCharacter.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogRainParty, Log, All);

namespace
{
bool HasValidStats(const FCharacterStatRow& Row)
{
    return !Row.CharacterId.IsNone() && !Row.DisplayName.IsEmpty()
        && FMath::IsFinite(Row.MaxHP) && Row.MaxHP > 0.f
        && FMath::IsFinite(Row.MaxStamina) && Row.MaxStamina > 0.f
        && FMath::IsFinite(Row.Attack) && Row.Attack >= 0.f
        && FMath::IsFinite(Row.Defense) && Row.Defense >= 0.f
        && FMath::IsFinite(Row.MoveSpeed) && Row.MoveSpeed > 0.f
        && FMath::IsFinite(Row.SkillCooldown) && Row.SkillCooldown >= 0.f
        && FMath::IsFinite(Row.MeleeReach) && Row.MeleeReach > 0.f
        && FMath::IsFinite(Row.AttackInterval) && Row.AttackInterval >= .05f
        && !Row.PortraitClass.IsNull() && Row.ActionClass != nullptr;
}
}

bool UPartyManagerComponent::Initialize(UDataTable* StatsTable, const TArray<FName>& PartyOrder)
{
    if (!StatsTable || StatsTable->GetRowStruct() != FCharacterStatRow::StaticStruct() || PartyOrder.IsEmpty())
    {
        UE_LOG(LogRainParty, Error, TEXT("Expected a character stat table and an ordered roster."));
        return false;
    }

    TArray<FRainPartyMember> NextMembers;
    NextMembers.Reserve(PartyOrder.Num());
    TSet<FName> SeenIds;
    const FName ActiveId = Members.IsValidIndex(ActiveSlot) ? Members[ActiveSlot].Stats.CharacterId : NAME_None;
    int32 NextActiveSlot = 0;
    for (const FName RowName : PartyOrder)
    {
        const FCharacterStatRow* Row = StatsTable->FindRow<FCharacterStatRow>(RowName, TEXT("Party initialization"), false);
        if (!Row || !HasValidStats(*Row) || SeenIds.Contains(Row->CharacterId))
        {
            UE_LOG(LogRainParty, Error, TEXT("Invalid or duplicate party member '%s' in %s."), *RowName.ToString(), *GetNameSafe(StatsTable));
            return false;
        }

        SeenIds.Add(Row->CharacterId);
        FRainPartyMember& Next = NextMembers.AddDefaulted_GetRef();
        Next.Stats = *Row;
        const FRainPartyMember* Previous = Members.FindByPredicate(
            [Row](const FRainPartyMember& Member) { return Member.Stats.CharacterId == Row->CharacterId; });
        Next.HP = Previous ? FMath::Min(Previous->HP, Row->MaxHP) : Row->MaxHP;
        Next.Stamina = Previous ? FMath::Min(Previous->Stamina, Row->MaxStamina) : Row->MaxStamina;
        Next.SkillReadyTime = Previous ? Previous->SkillReadyTime : 0.;
        if (Row->CharacterId == ActiveId)
        {
            NextActiveSlot = NextMembers.Num() - 1;
        }
    }

    Members = MoveTemp(NextMembers);
    ActiveSlot = NextActiveSlot;
    OnActiveMemberChanged.Broadcast(ActiveSlot);
    return true;
}

const FCharacterStatRow* UPartyManagerComponent::GetStats(int32 Slot) const
{
    return Members.IsValidIndex(Slot) ? &Members[Slot].Stats : nullptr;
}

bool UPartyManagerComponent::GetMemberStats(int32 Slot, FCharacterStatRow& OutStats) const
{
    if (const FCharacterStatRow* Row = GetStats(Slot))
    {
        OutStats = *Row;
        return true;
    }
    OutStats = FCharacterStatRow();
    return false;
}

bool UPartyManagerComponent::SelectSlot(int32 Slot)
{
    if (!Members.IsValidIndex(Slot) || Members[Slot].HP <= 0.f)
    {
        return false;
    }
    if (ActiveSlot != Slot)
    {
        ActiveSlot = Slot;
        OnActiveMemberChanged.Broadcast(Slot);
    }
    return true;
}

float UPartyManagerComponent::GetHP(int32 Slot) const
{
    return Members.IsValidIndex(Slot) ? Members[Slot].HP : 0.f;
}

float UPartyManagerComponent::GetStamina(int32 Slot) const
{
    return Members.IsValidIndex(Slot) ? Members[Slot].Stamina : 0.f;
}

bool UPartyManagerComponent::TrySpendStamina(int32 Slot, float Amount)
{
    if (!Members.IsValidIndex(Slot) || !FMath::IsFinite(Amount) || Amount < 0.f)
    {
        return false;
    }
    FRainPartyMember& Member = Members[Slot];
    if (Member.HP <= 0.f || Member.Stamina < Amount)
    {
        return false;
    }
    if (Amount > 0.f)
    {
        Member.Stamina -= Amount;
        OnVitalsChanged.Broadcast(Slot, Member.HP, Member.Stamina);
    }
    return true;
}

float UPartyManagerComponent::RestoreStamina(int32 Slot, float Amount)
{
    if (!Members.IsValidIndex(Slot) || !FMath::IsFinite(Amount) || Amount <= 0.f)
    {
        return 0.f;
    }
    FRainPartyMember& Member = Members[Slot];
    const float Gained = FMath::Min(Amount, Member.Stats.MaxStamina - Member.Stamina);
    if (Gained > 0.f)
    {
        Member.Stamina += Gained;
        OnVitalsChanged.Broadcast(Slot, Member.HP, Member.Stamina);
    }
    return Gained;
}

float UPartyManagerComponent::ApplyDamage(int32 Slot, float Amount)
{
    if (!Members.IsValidIndex(Slot) || !FMath::IsFinite(Amount) || Amount <= 0.f)
    {
        return 0.f;
    }
    FRainPartyMember& Member = Members[Slot];
    const float Lost = FMath::Min(Amount, Member.HP);
    if (Lost > 0.f)
    {
        Member.HP -= Lost;
        OnVitalsChanged.Broadcast(Slot, Member.HP, Member.Stamina);
    }
    return Lost;
}

void UPartyManagerComponent::RestAtHub()
{
    for (int32 Slot = 0; Slot < Members.Num(); ++Slot)
    {
        FRainPartyMember& Member = Members[Slot];
        if (Member.HP != Member.Stats.MaxHP || Member.Stamina != Member.Stats.MaxStamina)
        {
            Member.HP = Member.Stats.MaxHP;
            Member.Stamina = Member.Stats.MaxStamina;
            OnVitalsChanged.Broadcast(Slot, Member.HP, Member.Stamina);
        }
    }
}

float UPartyManagerComponent::HealMember(int32 Slot, float Amount)
{
    if (!Members.IsValidIndex(Slot) || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
    FRainPartyMember& Member = Members[Slot];
    if (Member.HP <= 0.f) return 0.f;
    const float Restored = FMath::Min(Amount, Member.Stats.MaxHP - Member.HP);
    if (Restored > 0.f)
    {
        Member.HP += Restored;
        OnVitalsChanged.Broadcast(Slot, Member.HP, Member.Stamina);
    }
    return Restored;
}

void UPartyManagerComponent::AddSoulStones(int32 Amount)
{
    if (Amount > 0) SoulStones += FMath::Min(Amount, MAX_int32 - SoulStones);
}

float UPartyManagerComponent::GetSkillRemaining(int32 Slot) const
{
    if (!GetWorld() || !Members.IsValidIndex(Slot)) return 0.f;
    return float(FMath::Max(0., Members[Slot].SkillReadyTime - GetWorld()->GetTimeSeconds()));
}

bool UPartyManagerComponent::TryBeginSkill(int32 Slot)
{
    if (!GetWorld() || Slot != ActiveSlot || GetHP(Slot) <= 0.f || GetSkillRemaining(Slot) > 0.f) return false;
    Members[Slot].SkillReadyTime = GetWorld()->GetTimeSeconds() + Members[Slot].Stats.SkillCooldown;
    return true;
}

bool UPartyManagerComponent::TryBeginBasicAttack(int32 Slot)
{
    const UWorld* World = GetWorld();
    if (!World || Slot != ActiveSlot || !Members.IsValidIndex(Slot) || Members[Slot].HP <= 0.f || World->GetTimeSeconds() < NextAttackTime)
    {
        return false;
    }
    // Keep the timer on the roster so rapid possession changes cannot restart a swing.
    NextAttackTime = World->GetTimeSeconds() + Members[Slot].Stats.AttackInterval;
    return true;
}
