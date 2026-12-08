#include "RainEncounterJournal.h"
#include "RainStationEncounter.h"

FRainEncounterRecord& URainEncounterJournal::RegisterEnemy(FName Id, const ARainStationEncounter& Enemy)
{
    FRainEncounterRecord& Record = Enemies.FindOrAdd(Id);
    if (Record.MaxHP <= 0.f)
    {
        Record.MaxHP = FMath::Max(1.f, Enemy.MaxHP);
        Record.HP = Record.MaxHP;
        Record.bRival = Enemy.bRival;
        Record.Home = Enemy.GetActorTransform();
        Record.Name = Enemy.NameText;
    }
    return Record;
}

bool URainEncounterJournal::GuardsCleared() const
{
    bool bHasGuards = false;
    for (const auto& Pair : Enemies)
    {
        if (!Pair.Value.bRival)
        {
            bHasGuards = true;
            if (Pair.Value.HP > 0.f) { return false; }
        }
    }
    return bHasGuards;
}

bool URainEncounterJournal::StationCleared() const
{
    bool bFoundRival = false;
    for (const auto& Pair : Enemies)
    {
        if (Pair.Value.HP > 0.f) return false;
        bFoundRival |= Pair.Value.bRival;
    }
    return bFoundRival;
}

bool URainEncounterJournal::TakeTicket()
{
    if (TicketState != ERainTicketState::InWorkshop) return false;
    TicketState = ERainTicketState::Carried;
    UE_LOG(LogTemp, Display, TEXT("RAIN_TICKET collected"));
    return true;
}

bool URainEncounterJournal::CanReturnTicket() const
{
    return TicketState == ERainTicketState::Carried && StationCleared();
}

bool URainEncounterJournal::ReturnTicket()
{
    if (!CanReturnTicket()) return false;
    TicketState = ERainTicketState::Returned;
    UE_LOG(LogTemp, Display, TEXT("RAIN_TICKET returned"));
    return true;
}

FText URainEncounterJournal::TicketObjective() const
{
    if (TicketState == ERainTicketState::Returned)
        return NSLOCTEXT("RainTicket", "Thanks", "서연이 남긴 답장  “다음 역까지는 같이 가요.”");
    if (TicketState == ERainTicketState::InWorkshop)
        return NSLOCTEXT("RainTicket", "Find", "서연의 부탁  ·  공방 책장에서 펼쳐진 책 찾기");
    return CanReturnTicket() ? NSLOCTEXT("RainTicket", "Return", "화곡역 조사를 마쳤다. 승차권을 서연에게 돌려주자.")
        : NSLOCTEXT("RainTicket", "Investigate", "승차권의 행선지  ·  마당을 지나 화곡역 조사하기");
}

int32 URainEncounterJournal::GetUnclaimedRewardCount() const
{
    int32 Count = 0;
    for (const auto& Pair : Enemies)
    {
        for (const FRainDroppedReward& Reward : Pair.Value.Rewards)
        {
            if (!Reward.bCollected) { ++Count; }
        }
    }
    return Count;
}

int32 URainEncounterJournal::GetDefeatedCount() const
{
    int32 Count = 0;
    for (const auto& Pair : Enemies)
    {
        if (Pair.Value.HP <= 0.f) { ++Count; }
    }
    return Count;
}
