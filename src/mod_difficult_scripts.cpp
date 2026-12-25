// 作者：牛皮德来

#include "ScriptMgr.h"
#include "Player.h"
#include "Config.h"
#include "Chat.h"
#include "SpellAuras.h"
#include "SpellAuraEffects.h"
#include "Unit.h"
#include "TemporarySummon.h"
#include "World.h"
#include "Difficult.h"
#include <algorithm>
#include <cmath>

Difficult* Difficult::instance()
{
	static Difficult instance;
	return &instance;
}

void Difficult::LoadDifficultSettings()
{	//这部分是优化用的，一次性计算对应函数是否会启用相应的调整，用来降低函数无数次调用时候的逻辑判断次数，并用 Disable 参数代替 Enable 参数，消除额外的一个!运算
	if (sDifficult->IsEnabled && sDifficult->IsHPEnabled)
	{
		if (sDifficult->IsHPRealMode)
		{
			sDifficult->HPRealDisable = false;
			sDifficult->HPSpawnDisable = false;
		}
		else
		{
			sDifficult->HPRealDisable = true;
			sDifficult->HPSpawnDisable = false;
		}
	}
	else
	{
		sDifficult->HPRealDisable = true;
		sDifficult->HPSpawnDisable = true;
	}

	if (sDifficult->IsEnabled && sDifficult->IsHealingEnabled)
		sDifficult->HealingDisable = false;
	else
		sDifficult->HealingDisable = true;

	if (sDifficult->IsEnabled && sDifficult->IsDamageEnabled)
		sDifficult->DamageDisable = false;
	else
		sDifficult->DamageDisable = true;

	sDifficult->SpellDiff.clear();
	sDifficult->GuaiDiff.clear();
	sDifficult->AreaDiff.clear();
	sDifficult->ZoneDiff.clear();
	sDifficult->MapDiff.clear();

	if (!sDifficult->IsEnabled)
	{
		return;		//这个为false的话,后面的override每个判定第一条都是直接return,所以不需要读取数据库了
	}

	if (QueryResult resultS = WorldDatabase.Query("SELECT * FROM 技能_难度调整"))
	{
		do
		{
			uint32 SpellID = (*resultS)[0].Get<uint32>();
			SpellDiffData data{};
			data.HaveDiff = 1;		//用来加快判断的
			data.OtherSpellPct = (*resultS)[1].Get<float>();
			sDifficult->SpellDiff[SpellID] = data;
		} while (resultS->NextRow());
	}

	if (QueryResult resultG = WorldDatabase.Query("SELECT * FROM 怪物_难度调整"))
	{
		do
		{
			uint32 GuaiID = (*resultG)[0].Get<uint32>();
			DifficultData data{};
			data.HaveDiff = 1;	//用来加快判断的,这样未命中的大部分怪可以快速结束匹配)
			data.NormalMode = ((*resultG)[1].Get<int>() & 1) == 1;
			data.HeroMode = ((*resultG)[1].Get<int>() & 2) == 2;
			if (!data.NormalMode && !data.HeroMode)
				continue;
			data.OtherMeleePct = (*resultG)[2].Get<float>();
			data.OtherSpellPct = (*resultG)[3].Get<float>();
			data.OtherHPPct = (*resultG)[4].Get<float>();
			data.OtherHP = ((*resultG)[5].Get<int>() & 1) == 1;
			data.TakenMeleePct = (*resultG)[6].Get<float>();
			data.TakenSpellPct = (*resultG)[7].Get<float>();
			sDifficult->GuaiDiff[GuaiID] = data;
		} while (resultG->NextRow());
	}

	if (QueryResult resultA = WorldDatabase.Query("SELECT * FROM 地区（小）难度调整"))
	{
		do
		{
			uint32 AreaId = (*resultA)[0].Get<uint32>();
			DifficultData data{};
			data.HaveDiff = 1;	//用来加快判断的,这样未命中的大部分底图可以用3个&&判断结束过程,但是需要调整的怪从最大12个判断增加到最大15个判断(不用的地图对应sql条目删除可最优匹配)
			data.NormalMode = ((*resultA)[1].Get<int>() & 1) == 1;
			data.HeroMode = ((*resultA)[1].Get<int>() & 2) == 2;
			if (!data.NormalMode && !data.HeroMode)
				continue;
			data.HealingNerfPct = (*resultA)[2].Get<float>();
			data.OtherMeleePct = (*resultA)[3].Get<float>();
			data.BossMeleePct = (*resultA)[4].Get<float>();
			data.OtherSpellPct = (*resultA)[5].Get<float>();
			data.BossSpellPct = (*resultA)[6].Get<float>();
			data.OtherDamage = ((*resultA)[7].Get<int>() & 1) == 1;
			data.BossDamage = ((*resultA)[7].Get<int>() & 2) == 2;
			data.OtherHPPct = (*resultA)[8].Get<float>();
			data.BossHPPct = (*resultA)[9].Get<float>();
			data.OtherHP = ((*resultA)[10].Get<int>() & 1) == 1;
			data.BossHP = ((*resultA)[10].Get<int>() & 2) == 2;
			sDifficult->AreaDiff[AreaId] = data;
		} while (resultA->NextRow());
	}

	if (QueryResult resultZ = WorldDatabase.Query("SELECT * FROM 地带（中）难度调整"))
	{
		do
		{
			uint32 ZoneId = (*resultZ)[0].Get<uint32>();
			DifficultData data{};
			data.HaveDiff = 1;
			data.NormalMode = ((*resultZ)[1].Get<int>() & 1) == 1;
			data.HeroMode = ((*resultZ)[1].Get<int>() & 2) == 2;
			if (!data.NormalMode && !data.HeroMode)
				continue;
			data.HealingNerfPct = (*resultZ)[2].Get<float>();
			data.OtherMeleePct = (*resultZ)[3].Get<float>();
			data.BossMeleePct = (*resultZ)[4].Get<float>();
			data.OtherSpellPct = (*resultZ)[5].Get<float>();
			data.BossSpellPct = (*resultZ)[6].Get<float>();
			data.OtherDamage = ((*resultZ)[7].Get<int>() & 1) == 1;
			data.BossDamage = ((*resultZ)[7].Get<int>() & 2) == 2;
			data.OtherHPPct = (*resultZ)[8].Get<float>();
			data.BossHPPct = (*resultZ)[9].Get<float>();
			data.OtherHP = ((*resultZ)[10].Get<int>() & 1) == 1;
			data.BossHP = ((*resultZ)[10].Get<int>() & 2) == 2;
			sDifficult->ZoneDiff[ZoneId] = data;
		} while (resultZ->NextRow());
	}

	if (QueryResult resultM = WorldDatabase.Query("SELECT * FROM 地图（大）难度调整"))
	{
		do
		{
			uint32 MapId = (*resultM)[0].Get<uint32>();
			DifficultData data{};
			data.HaveDiff = 1;
			data.NormalMode = ((*resultM)[1].Get<int>() & 1) == 1;
			data.HeroMode = ((*resultM)[1].Get<int>() & 2) == 2;
			if (!data.NormalMode && !data.HeroMode)
				continue;
			data.HealingNerfPct = (*resultM)[2].Get<float>();
			data.OtherMeleePct = (*resultM)[3].Get<float>();
			data.BossMeleePct = (*resultM)[4].Get<float>();
			data.OtherSpellPct = (*resultM)[5].Get<float>();
			data.BossSpellPct = (*resultM)[6].Get<float>();
			data.OtherDamage = ((*resultM)[7].Get<int>() & 1) == 1;
			data.BossDamage = ((*resultM)[7].Get<int>() & 2) == 2;
			data.OtherHPPct = (*resultM)[8].Get<float>();
			data.BossHPPct = (*resultM)[9].Get<float>();
			data.OtherHP = ((*resultM)[10].Get<int>() & 1) == 1;
			data.BossHP = ((*resultM)[10].Get<int>() & 2) == 2;
			sDifficult->MapDiff[MapId] = data;
		} while (resultM->NextRow());
	}
}

namespace
{
	bool IsPlayerSide(Unit const* unit)
	{
#if defined(MOD_PRESENT_NPCBOTS)
		return unit->IsPlayer() || unit->IsPet() || unit->IsGuardian() || unit->IsNPCBotOrPet();
#else
		return unit->IsPlayer() || unit->IsPet() || unit->IsGuardian();
#endif
	}

	float GetCreatureRankHpRate(uint32 rank)
	{
		switch (rank)
		{
			case CREATURE_ELITE_NORMAL:
				return sWorld->getRate(RATE_CREATURE_NORMAL_HP);
			case CREATURE_ELITE_ELITE:
				return sWorld->getRate(RATE_CREATURE_ELITE_ELITE_HP);
			case CREATURE_ELITE_RAREELITE:
				return sWorld->getRate(RATE_CREATURE_ELITE_RAREELITE_HP);
			case CREATURE_ELITE_WORLDBOSS:
				return sWorld->getRate(RATE_CREATURE_ELITE_WORLDBOSS_HP);
			case CREATURE_ELITE_RARE:
				return sWorld->getRate(RATE_CREATURE_ELITE_RARE_HP);
			default:
				return sWorld->getRate(RATE_CREATURE_ELITE_ELITE_HP);
		}
	}

	bool ModeMatches(DifficultData const& d, bool raidHero)
	{
		return d.HaveDiff && ((d.HeroMode && raidHero) || (d.NormalMode && !raidHero));
	}

	DifficultData const* FindGuaiDiff(uint32 entry, bool raidHero)
	{
		if (!sDifficult->GuaiDiff.empty())
			if (auto it = sDifficult->GuaiDiff.find(entry); it != sDifficult->GuaiDiff.end() && ModeMatches(it->second, raidHero))
				return &it->second;
		return nullptr;
	}

	DifficultData const* FindLocationDiff(Unit const* unit, bool raidHero)
	{
		if (!sDifficult->AreaDiff.empty())
			if (auto it = sDifficult->AreaDiff.find(unit->GetAreaId()); it != sDifficult->AreaDiff.end() && ModeMatches(it->second, raidHero))
				return &it->second;
		if (!sDifficult->ZoneDiff.empty())
			if (auto it = sDifficult->ZoneDiff.find(unit->GetZoneId()); it != sDifficult->ZoneDiff.end() && ModeMatches(it->second, raidHero))
				return &it->second;
		if (!sDifficult->MapDiff.empty())
			if (auto it = sDifficult->MapDiff.find(unit->GetMapId()); it != sDifficult->MapDiff.end() && ModeMatches(it->second, raidHero))
				return &it->second;
		return nullptr;
	}

	bool GetCreatureDamagePct(Creature* attacker, bool raidHero, bool isMelee, float& outPct)
	{
		if (DifficultData const* diff = FindGuaiDiff(attacker->GetEntry(), raidHero))
		{
			outPct = isMelee ? diff->OtherMeleePct : diff->OtherSpellPct;
			return true;
		}

		DifficultData const* diff = FindLocationDiff(attacker, raidHero);
		if (!diff)
			return false;

		if (attacker->isWorldBoss() || attacker->IsDungeonBoss())
		{
			if (!diff->BossDamage)
				return false;
			outPct = isMelee ? diff->BossMeleePct : diff->BossSpellPct;
			return true;
		}

		if (!diff->OtherDamage)
			return false;
		outPct = isMelee ? diff->OtherMeleePct : diff->OtherSpellPct;
		return true;
	}
}

class Mod_Difficult_AllCreatureScript : public AllCreatureScript
{
public:
	Mod_Difficult_AllCreatureScript() : AllCreatureScript("Mod_Difficult_AllCreatureScript") {}

	void OnCreatureSelectLevel(const CreatureTemplate* creatureTemplate, Creature* creature) override
		//void OnAllCreatureUpdate(Creature* creature, uint32 /*diff*/) override
	{
		if (sDifficult->HPSpawnDisable || !creature || !creature->GetMap())
			return;

		if ((creature->IsHunterPet() || creature->IsPet() || creature->IsSummon()) && creature->IsControlledByPlayer())
			return;

		if (TempSummon const* summon = creature->ToTempSummon())
			if (summon->GetSummonerGUID().IsPlayer())
				return;

		if (creature->IsCritter() || creature->IsTotem() || creature->IsTrigger())
			return;

		//如果启用了NPCbot机器人，则条件编译例外机器人血量调整
#if defined(MOD_PRESENT_NPCBOTS)
		if (creature->IsNPCBotOrPet())
			return;
#endif

		float hpMult = 1.0f;
		if (!GetCreatureHpPct(creature, hpMult) || hpMult <= 0.0f)
			return;

		CreatureBaseStats const* origCreatureStats = sObjectMgr->GetCreatureBaseStats(creature->GetLevel(), creatureTemplate->unit_class);
		uint32 baseHealth = std::max<uint32>(1, origCreatureStats->GenerateHealth(creatureTemplate));
		uint32 newHp = std::max<uint32>(1, static_cast<uint32>(std::round(baseHealth * GetCreatureRankHpRate(creatureTemplate->rank) * hpMult)));

		if (creature->GetFlatModifierValue(UNIT_MOD_HEALTH, BASE_VALUE) == static_cast<float>(newHp))
			return;	//血量修改前后一致,直接退出

		float hpPct = creature->GetHealthPct();
		creature->SetCreateHealth(newHp);
		creature->SetMaxHealth(newHp);
		creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(newHp));
		if (hpPct >= 100.0f)	//修改后当前血量超过100%的,主要针对血量调低情况下,修改为当前血量为调整后的满血血量
			creature->SetFullHealth();
		if (!creature->IsInCombat())
			creature->ResetPlayerDamageReq();
	}

	void OnAllCreatureUpdate(Creature* creature, uint32 /*diff*/) override
	{
		if (sDifficult->HPRealDisable || !creature || !creature->IsAlive() || !creature->GetMap())
			return;

		if ((creature->IsHunterPet() || creature->IsPet() || creature->IsSummon()) && creature->IsControlledByPlayer())
			return;

		if (TempSummon const* summon = creature->ToTempSummon())
			if (summon->GetSummonerGUID().IsPlayer())
				return;

		if (creature->IsCritter() || creature->IsTotem() || creature->IsTrigger())
			return;

		//如果启用了NPCbot机器人，则条件编译例外机器人血量调整
#if defined(MOD_PRESENT_NPCBOTS)
		if (creature->IsNPCBotOrPet())
			return;
#endif

		float hpMult = 1.0f;
		if (!GetCreatureHpPct(creature, hpMult) || hpMult <= 0.0f)
			return;

		CreatureTemplate const* creatureTemplate = creature->GetCreatureTemplate();
		CreatureBaseStats const* origCreatureStats = sObjectMgr->GetCreatureBaseStats(creature->GetLevel(), creatureTemplate->unit_class);
		uint32 baseHealth = std::max<uint32>(1, origCreatureStats->GenerateHealth(creatureTemplate));
		uint32 newHp = std::max<uint32>(1, static_cast<uint32>(std::round(baseHealth * GetCreatureRankHpRate(creatureTemplate->rank) * hpMult)));

		if (creature->GetFlatModifierValue(UNIT_MOD_HEALTH, BASE_VALUE) == static_cast<float>(newHp))
			return;	//血量修改前后一致,直接退出

		float hpPct = creature->GetHealthPct();
		//creature->SetCreateHealth(newHp);
		//creature->SetMaxHealth(newHp);	//这个实时调血的一定不能加,加了后会导致战斗中用技能调整血量的boss回血不满或者复活后不满血
		creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(newHp));
		if (hpPct >= 100.0f)	//修改后当前血量超过100%的,主要针对血量调低情况下,修改为当前血量为调整后的满血血量
			creature->SetFullHealth();
		if (!creature->IsInCombat())
			creature->ResetPlayerDamageReq();
	}

private:
	static bool GetCreatureHpPct(Creature* creature, float& outPct)
	{
		bool RaidHero = creature->GetMap()->IsRaidOrHeroicDungeon();
		if (DifficultData const* diff = FindGuaiDiff(creature->GetEntry(), RaidHero))
		{
			if (diff->OtherHP)
			{
				outPct = diff->OtherHPPct;
				return true;
			}
			return false;
		}

		DifficultData const* diff = FindLocationDiff(creature, RaidHero);
		if (!diff)
			return false;

		if (creature->isWorldBoss() || creature->IsDungeonBoss())
		{
			if (diff->BossHP)
			{
				outPct = diff->BossHPPct;
				return true;
			}
		}
		else if (diff->OtherHP)
		{
			outPct = diff->OtherHPPct;
			return true;
		}
		return false;
	}
};

class Mod_Difficult_UnitScript : public UnitScript
{
public:
	//Mod_Difficult_UnitScript() : UnitScript("Mod_Difficult_UnitScript") { }
	Mod_Difficult_UnitScript() : UnitScript("Mod_Difficult_UnitScript", true, { UNITHOOK_MODIFY_HEAL_RECEIVED, UNITHOOK_ON_AURA_APPLY, UNITHOOK_MODIFY_MELEE_DAMAGE, UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN, UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK }) {}

	void ModifyHealReceived(Unit* target, Unit* healer, uint32& heal, SpellInfo const* spellInfo) override
	{
		if (sDifficult->HealingDisable || heal == 0 || !target || !target->GetMap() || !spellInfo)
			return;

		if (!IsPlayerSide(target))
			return;

		if (spellInfo->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES) || spellInfo->Mechanic == MECHANIC_BANDAGE) // 跳过不受影响的法术（药水）
			return;

		bool RaidHero = target->GetMap()->IsRaidOrHeroicDungeon();  //获取地图是否团队或者英雄本,下面判定是否 英雄本开启调整,且怪在英雄本 或者 普通本开启调整,且怪在普通本
		uint32 originHeal = heal;

		if (DifficultData const* diff = FindLocationDiff(target, RaidHero))
			heal = heal * diff->HealingNerfPct;

		if (sDifficult->IsDebugEnabled && heal != originHeal && healer)
		{
			if (Player* player = healer->ToPlayer())	//只对玩家做debug,并且只提醒治疗者
			{
				if (player->GetSession())
					ChatHandler(player->GetSession()).PSendSysMessage("奶技能  {} {} 疗效从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, originHeal, heal);
			}
		}
	}

	void OnAuraApply(Unit* target, Aura* aura) override
	{
		if (sDifficult->HealingDisable || !target || !target->GetMap() || !aura)
			return;

		SpellInfo const* spellInfo = aura->GetSpellInfo();
		if (!spellInfo || spellInfo->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES) || !spellInfo->HasAura(SPELL_AURA_SCHOOL_ABSORB))
			return;

		if (!IsPlayerSide(target))
			return;

		bool RaidHero = target->GetMap()->IsRaidOrHeroicDungeon();  //获取地图是否团队或者英雄本,下面判定是否 英雄本开启调整,且怪在英雄本 或者 普通本开启调整,且怪在普通本
		DifficultData const* diff = FindLocationDiff(target, RaidHero);
		if (!diff || diff->HealingNerfPct == 1.0f)
			return;

		float NerfPct = diff->HealingNerfPct;
		for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
		{
			AuraEffect* eff = aura->GetEffect(i);
			if (!eff || eff->GetAuraType() != SPELL_AURA_SCHOOL_ABSORB)
				continue;

			int32 absorb = eff->GetAmount();
			eff->SetAmount(static_cast<int32>(absorb * NerfPct));

			if (sDifficult->IsDebugEnabled && aura->GetCaster())
			{
				if (Player* player = aura->GetCaster()->ToPlayer())
				{
					if (player->GetSession())
						ChatHandler(player->GetSession()).PSendSysMessage("技减伤  {} {} 吸收从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, absorb, eff->GetAmount());
				}
			}
		}
	}

	void ModifyMeleeDamage(Unit* target, Unit* attacker, uint32& damage) override
	{
		if (sDifficult->DamageDisable || damage == 0 || !attacker || !attacker->GetMap() || !target || !target->GetMap())
			return;

		bool RaidHero = target->GetMap()->IsRaidOrHeroicDungeon();  //获取地图是否团队或者英雄本,下面判定是否 英雄本开启调整,且怪在英雄本 或者 普通本开启调整,且怪在普通本
		uint32 originDamage = damage;

		if (target->ToCreature() && !IsPlayerSide(target))
		{
			if (DifficultData const* diff = FindGuaiDiff(target->GetEntry(), RaidHero))
			{
				damage *= diff->TakenMeleePct;	//单独承受物理伤害,只分副本难度,不分小怪和boss

				if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
				{
					if (Player* player = attacker->ToPlayer())	//只对玩家造成的物理伤害做debug
					{
						if (player->GetSession())
						{
							ChatHandler(player->GetSession()).PSendSysMessage("怪承受肉搏  伤害从 {} 调整为 {}", originDamage, damage);
						}
					}
				}
			}
			return;    //如果目标是怪,直接返回,不需要返回damage,因为damage是引用,修改就生效
		}

		if (!IsPlayerSide(target) || !attacker->ToCreature() || IsPlayerSide(attacker))
			return;

		float dmgPct = 1.0f;
		if (!GetCreatureDamagePct(attacker->ToCreature(), RaidHero, true, dmgPct))
			return;
		damage *= dmgPct;

		if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
		{
			if (Player* player = target->ToPlayer())	//只对玩家做debug,对玩家的宠物和守卫不检查
			{
				if (player->GetSession())
				{
					ChatHandler(player->GetSession()).PSendSysMessage("怪肉搏  伤害从 {} 调整为 {}", originDamage, damage);
				}
			}
		}
	}

	void ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override
	{
		if (sDifficult->DamageDisable || damage <= 0 || !spellInfo)
			return;

		//单独改列出的技能伤害,一旦修改完成,不再修改怪和副本难度对应的技能伤害
		if (!sDifficult->SpellDiff.empty())
			if (auto it = sDifficult->SpellDiff.find(spellInfo->Id); it != sDifficult->SpellDiff.end() && it->second.HaveDiff)
			{
				damage *= it->second.OtherSpellPct;
				return;
			}

		if (!attacker || !attacker->GetMap() || !target || !target->GetMap())
			return;

		bool RaidHero = target->GetMap()->IsRaidOrHeroicDungeon();  //获取地图是否团队或者英雄本,下面判定是否 英雄本开启调整,且怪在英雄本 或者 普通本开启调整,且怪在普通本
		int32 originDamage = damage;

		if (target->ToCreature() && !IsPlayerSide(target))
		{
			if (DifficultData const* diff = FindGuaiDiff(target->GetEntry(), RaidHero))
			{
				damage *= diff->TakenSpellPct;	//单独承受法术伤害,只分副本难度,不分小怪和boss

				if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
				{
					if (Player* player = attacker->ToPlayer())	//只对玩家造成的法术伤害做debug
					{
						if (player->GetSession())
						{
							ChatHandler(player->GetSession()).PSendSysMessage("怪承受技能  {} {} 伤害从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, originDamage, damage);
						}
					}
				}
			}
			return;    //如果目标是怪,直接返回,不需要返回damage,因为damage是引用,修改就生效
		}

		if (!IsPlayerSide(target) || !attacker->ToCreature() || IsPlayerSide(attacker))
			return;

		float dmgPct = 1.0f;
		if (!GetCreatureDamagePct(attacker->ToCreature(), RaidHero, false, dmgPct))
			return;
		damage *= dmgPct;

		if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
		{
			if (Player* player = target->ToPlayer())	//只对玩家做debug,对玩家的宠物和守卫不检查
			{
				if (player->GetSession())
				{
					ChatHandler(player->GetSession()).PSendSysMessage("怪技能  {} {} 伤害从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, originDamage, damage);
				}
			}
		}
	}

	void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* spellInfo) override
	{
		if (sDifficult->DamageDisable || damage == 0 || !spellInfo)
			return;

		// 核心 HandlePeriodicHealAurasTick 也会调用本钩子，跳过纯持续治疗(HOT)避免误改
		if (spellInfo->HasAura(SPELL_AURA_PERIODIC_HEAL) &&
			!spellInfo->HasAura(SPELL_AURA_PERIODIC_DAMAGE) &&
			!spellInfo->HasAura(SPELL_AURA_PERIODIC_DAMAGE_PERCENT) &&
			!spellInfo->HasAura(SPELL_AURA_PERIODIC_LEECH))
			return;

		//单独改列出的技能伤害,一旦修改完成,不再修改怪和副本难度对应的技能伤害
		if (!sDifficult->SpellDiff.empty())
			if (auto it = sDifficult->SpellDiff.find(spellInfo->Id); it != sDifficult->SpellDiff.end() && it->second.HaveDiff)
			{
				damage *= it->second.OtherSpellPct;
				return;
			}

		if (!attacker || !attacker->GetMap() || !target || !target->GetMap())
			return;

		bool RaidHero = target->GetMap()->IsRaidOrHeroicDungeon();  //获取地图是否团队或者英雄本,下面判定是否 英雄本开启调整,且怪在英雄本 或者 普通本开启调整,且怪在普通本
		uint32 originDamage = damage;

		if (target->ToCreature() && !IsPlayerSide(target))
		{
			if (DifficultData const* diff = FindGuaiDiff(target->GetEntry(), RaidHero))
			{
				damage *= diff->TakenSpellPct;	//单独承受法术伤害,只分副本难度,不分小怪和boss

				if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
				{
					if (Player* player = attacker->ToPlayer())	//只对玩家造成的法术伤害做debug
					{
						if (player->GetSession())
						{
							ChatHandler(player->GetSession()).PSendSysMessage("怪承受Dot  {} {} 伤害从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, originDamage, damage);
						}
					}
				}
			}
			return;    //如果目标是怪,直接返回,不需要返回damage,因为damage是引用,修改就生效
		}

		if (!IsPlayerSide(target) || !attacker->ToCreature() || IsPlayerSide(attacker))
			return;

		float dmgPct = 1.0f;
		if (!GetCreatureDamagePct(attacker->ToCreature(), RaidHero, false, dmgPct))
			return;
		damage *= dmgPct;

		if (sDifficult->IsDebugEnabled && damage != originDamage)	//前面有目标不为null的判定,所以这里不用加target为空的检查
		{
			if (Player* player = target->ToPlayer())	//只对玩家做debug,对玩家的宠物和守卫不检查
			{
				if (player->GetSession())
				{
					ChatHandler(player->GetSession()).PSendSysMessage("怪Dot   {} {} 伤害从 {} 调整为 {}", spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()], spellInfo->Id, originDamage, damage);
				}
			}
		}
	}
};

class Mod_Difficult_WorldScript : public WorldScript
{
public:
	Mod_Difficult_WorldScript() : WorldScript("Mod_Difficult_WorldScript", { WORLDHOOK_ON_AFTER_CONFIG_LOAD }) {}

	void OnAfterConfigLoad(bool /*reload*/) override
	{
		sDifficult->IsEnabled = sConfigMgr->GetOption<bool>("ModDifficult.Enable", false);
		sDifficult->IsDebugEnabled = sConfigMgr->GetOption<bool>("ModDifficult.Debug", false);
		sDifficult->IsHealingEnabled = sConfigMgr->GetOption<bool>("ModDifficult.Healing", false);
		sDifficult->IsDamageEnabled = sConfigMgr->GetOption<bool>("ModDifficult.Damage", false);
		sDifficult->IsHPEnabled = sConfigMgr->GetOption<bool>("ModDifficult.HP", false);
		sDifficult->IsHPRealMode = sConfigMgr->GetOption<bool>("ModDifficult.HPRealMode", false);
		sDifficult->LoadDifficultSettings();
	}
};

// Add all scripts in one
void AddModDifficultScripts()
{
	new Mod_Difficult_WorldScript();
	new Mod_Difficult_AllCreatureScript();
	new Mod_Difficult_UnitScript();
}
