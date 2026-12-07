/*
 * MacroQuest: The extension platform for EverQuest
 * Copyright (C) 2002-present MacroQuest Authors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License, version 2, as published by
 * the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "pch.h"
#include "MQ2DataTypes.h"

namespace mq::datatypes {

enum class DecalMembers
{
	ID = 1,
	Name,
	DecalID,
	Element,
	Shape,
	Owner,
	Target,
	Fixed,
	Visible,
	Y,
	X,
	Z,
	Center,
	Loc,
	Radius,
	Width,
	Length,
	ArcStart,
	ArcEnd,
	Distance,
	Distance3D,
	Inside,
	DistanceToEdge,
	TimeLeft,
	Color,
	Search,
};

MQDecalType::MQDecalType() : MQ2Type("decal")
{
	ScopedTypeMember(DecalMembers, ID);
	ScopedTypeMember(DecalMembers, Name);
	ScopedTypeMember(DecalMembers, DecalID);
	ScopedTypeMember(DecalMembers, Element);
	ScopedTypeMember(DecalMembers, Shape);
	ScopedTypeMember(DecalMembers, Owner);
	ScopedTypeMember(DecalMembers, Target);
	ScopedTypeMember(DecalMembers, Fixed);
	ScopedTypeMember(DecalMembers, Visible);
	ScopedTypeMember(DecalMembers, Y);
	ScopedTypeMember(DecalMembers, X);
	ScopedTypeMember(DecalMembers, Z);
	ScopedTypeMember(DecalMembers, Center);
	ScopedTypeMember(DecalMembers, Loc);
	ScopedTypeMember(DecalMembers, Radius);
	ScopedTypeMember(DecalMembers, Width);
	ScopedTypeMember(DecalMembers, Length);
	ScopedTypeMember(DecalMembers, ArcStart);
	ScopedTypeMember(DecalMembers, ArcEnd);
	ScopedTypeMember(DecalMembers, Distance);
	ScopedTypeMember(DecalMembers, Distance3D);
	ScopedTypeMember(DecalMembers, Inside);
	ScopedTypeMember(DecalMembers, DistanceToEdge);
	ScopedTypeMember(DecalMembers, TimeLeft);
	ScopedTypeMember(DecalMembers, Color);
	ScopedTypeMember(DecalMembers, Search);
}

static bool IsDecalOnSpawn(const DecalIndicatorEntry& decal)
{
	return decal.Type == eDecalCircleOnSpawn || decal.Type == eDecalConeOnSpawn || decal.Type == eDecalConeSpawnToSpawn;
}

static bool IsDecalCircle(const DecalIndicatorEntry& decal)
{
	return decal.Type == eDecalCircleAtLocation || decal.Type == eDecalCircleOnSpawn;
}

static bool IsDecalCone(const DecalIndicatorEntry& decal)
{
	return decal.Type == eDecalConeOnSpawn || decal.Type == eDecalConeSpawnToSpawn;
}

// A color of 0 uses the ini color; otherwise the high byte is the alpha.
static bool IsDecalVisible(const DecalIndicatorEntry& decal)
{
	return decal.Color == 0 || (decal.Color >> 24) != 0;
}

static const char* GetDecalShape(const DecalIndicatorEntry& decal)
{
	switch (decal.Type)
	{
	case eDecalCircleAtLocation:
	case eDecalCircleOnSpawn:
		return "Circle";

	case eDecalRectangleAtLocation:
		return "Rectangle";

	case eDecalConeOnSpawn:
	case eDecalConeSpawnToSpawn:
		return "Cone";

	default:
		return "Unknown";
	}
}

static const char* GetDecalName(const DecalIndicatorEntry& decal)
{
	bool found = false;
	const char* name = pDBStr ? pDBStr->GetString(decal.DecalID, eDecal, &found) : nullptr;
	return found && name ? name : "DecalDefault";
}

// The dcl_ decals are named for a resist type; the others have no element.
static const char* GetDecalElement(const DecalIndicatorEntry& decal)
{
	struct DecalElement
	{
		const char* decalName;
		const char* element;
	};

	static const DecalElement elements[] = {
		{ "dcl_physical", "Physical" },
		{ "dcl_fire", "Fire" },
		{ "dcl_cold", "Cold" },
		{ "dcl_magic", "Magic" },
		{ "dcl_poison", "Poison" },
		{ "dcl_disease", "Disease" },
		{ "dcl_corruption", "Corruption" },
		{ "dcl_chromatic", "Chromatic" },
		{ "dcl_prismatic", "Prismatic" },
	};

	const char* name = GetDecalName(decal);
	for (const DecalElement& entry : elements)
	{
		if (ci_equals(name, entry.decalName))
			return entry.element;
	}

	return "None";
}

// Decals on a spawn are drawn at the spawn's current position.
static bool GetDecalCenter(const DecalIndicatorEntry& decal, CVector3& center)
{
	if (!IsDecalOnSpawn(decal))
	{
		center = { decal.X, decal.Y, decal.Z };
		return true;
	}

	if (PlayerClient* pSpawn = GetSpawnByID(decal.ID))
	{
		center = { pSpawn->X, pSpawn->Y, pSpawn->Z };
		return true;
	}

	return false;
}

static float GetDecalDistance(const DecalIndicatorEntry& decal)
{
	CVector3 center;
	if (!pLocalPlayer || !GetDecalCenter(decal, center))
		return std::numeric_limits<float>::max();

	return GetDistance(pLocalPlayer->X, pLocalPlayer->Y, center.X, center.Y);
}

static bool DecalMatchesSearch(const DecalIndicatorEntry& decal, std::string_view search)
{
	char arg[MAX_STRING] = { 0 };
	std::string searchStr(search);

	for (int i = 1; GetArg(arg, searchStr.c_str(), i)[0]; ++i)
	{
		if (ci_equals(arg, "spawn"))
		{
			GetArg(arg, searchStr.c_str(), ++i);
			PlayerClient* pSpawn = IsDecalOnSpawn(decal) ? GetSpawnByID(decal.ID) : nullptr;
			bool matches = IsNumber(arg)
				? IsDecalOnSpawn(decal) && decal.ID == static_cast<uint32_t>(GetIntFromString(arg, 0))
				: pSpawn && ci_find_substr(pSpawn->DisplayedName, arg) != -1;
			if (!matches)
				return false;
		}
		else if (ci_equals(arg, "shape"))
		{
			GetArg(arg, searchStr.c_str(), ++i);
			if (!ci_equals(GetDecalShape(decal), arg))
				return false;
		}
		else if (ci_equals(arg, "fixed"))
		{
			if (IsDecalOnSpawn(decal))
				return false;
		}
		else if (ci_equals(arg, "visible"))
		{
			if (!IsDecalVisible(decal))
				return false;
		}
		else if (IsNumber(arg))
		{
			if (decal.DecalID != GetIntFromString(arg, 0))
				return false;
		}
		else if (!ci_equals(GetDecalShape(decal), arg) && !ci_equals(GetDecalName(decal), arg) && !ci_equals(GetDecalElement(decal), arg))
		{
			return false;
		}
	}

	return true;
}

// Matching decals, nearest first.
static std::vector<DecalIndicatorEntry> FindDecals(std::string_view search)
{
	std::vector<DecalIndicatorEntry> result;
	if (GetGameState() != GAMESTATE_INGAME)
		return result;

	for (const DecalIndicatorEntry& decal : DecalIndicatorManager::Instance().Decals)
	{
		if (DecalMatchesSearch(decal, search))
			result.push_back(decal);
	}

	std::stable_sort(result.begin(), result.end(),
		[](const DecalIndicatorEntry& a, const DecalIndicatorEntry& b) { return GetDecalDistance(a) < GetDecalDistance(b); });

	return result;
}

bool MQDecalType::GetMember(MQVarPtr VarPtr, const char* Member, char* Index, MQTypeVar& Dest)
{
	MQTypeMember* pMember = MQDecalType::FindMember(Member);
	if (!pMember)
		return false;

	if (static_cast<DecalMembers>(pMember->ID) == DecalMembers::Search)
	{
		std::vector<DecalIndicatorEntry> decals = FindDecals(Index);
		Dest = MakeTypeVar(decals.empty() ? nullptr : &decals[0]);
		return true;
	}

	std::shared_ptr<DecalIndicatorEntry> pDecal = VarPtr.Get<DecalIndicatorEntry>();
	if (!pDecal)
		return false;

	const DecalIndicatorEntry& decal = *pDecal;

	switch (static_cast<DecalMembers>(pMember->ID))
	{
	case DecalMembers::ID:
		Dest.Set(decal.ID);
		Dest.Type = pIntType;
		return true;

	case DecalMembers::Name:
		strcpy_s(DataTypeTemp, GetDecalName(decal));
		Dest.Ptr = &DataTypeTemp[0];
		Dest.Type = pStringType;
		return true;

	case DecalMembers::DecalID:
		Dest.Set(decal.DecalID);
		Dest.Type = pIntType;
		return true;

	case DecalMembers::Element:
		strcpy_s(DataTypeTemp, GetDecalElement(decal));
		Dest.Ptr = &DataTypeTemp[0];
		Dest.Type = pStringType;
		return true;

	case DecalMembers::Shape:
		strcpy_s(DataTypeTemp, GetDecalShape(decal));
		Dest.Ptr = &DataTypeTemp[0];
		Dest.Type = pStringType;
		return true;

	case DecalMembers::Fixed:
		Dest.Set(!IsDecalOnSpawn(decal));
		Dest.Type = pBoolType;
		return true;

	case DecalMembers::Owner:
	{
		PlayerClient* pOwner = IsDecalOnSpawn(decal) ? GetSpawnByID(decal.ID) : nullptr;
		if (!pOwner)
			return false;
		Dest = pSpawnType->MakeTypeVar(pOwner);
		return true;
	}

	case DecalMembers::Target:
	{
		PlayerClient* pTarget = decal.Type == eDecalConeSpawnToSpawn ? GetSpawnByID(static_cast<uint32_t>(decal.Length)) : nullptr;
		if (!pTarget)
			return false;
		Dest = pSpawnType->MakeTypeVar(pTarget);
		return true;
	}

	case DecalMembers::Y:
	case DecalMembers::X:
	case DecalMembers::Z:
	case DecalMembers::Center:
	case DecalMembers::Loc:
	{
		CVector3 center;
		if (!GetDecalCenter(decal, center))
			return false;

		switch (static_cast<DecalMembers>(pMember->ID))
		{
		case DecalMembers::Y:
			Dest.Set(center.Y);
			Dest.Type = pFloatType;
			return true;

		case DecalMembers::X:
			Dest.Set(center.X);
			Dest.Type = pFloatType;
			return true;

		case DecalMembers::Z:
			Dest.Set(center.Z);
			Dest.Type = pFloatType;
			return true;

		case DecalMembers::Center:
			sprintf_s(DataTypeTemp, "%.2f %.2f %.2f", center.Y, center.X, center.Z);
			break;

		default:
			sprintf_s(DataTypeTemp, "%.2f, %.2f", center.Y, center.X);
			break;
		}

		Dest.Ptr = &DataTypeTemp[0];
		Dest.Type = pStringType;
		return true;
	}

	case DecalMembers::Distance:
	case DecalMembers::Distance3D:
	{
		CVector3 center;
		if (!pLocalPlayer || !GetDecalCenter(decal, center))
			return false;

		if (static_cast<DecalMembers>(pMember->ID) == DecalMembers::Distance)
			Dest.Set(GetDistance(pLocalPlayer->X, pLocalPlayer->Y, center.X, center.Y));
		else
			Dest.Set(GetDistance(pLocalPlayer->X, pLocalPlayer->Y, pLocalPlayer->Z, center.X, center.Y, center.Z));
		Dest.Type = pFloatType;
		return true;
	}

	case DecalMembers::Radius:
		if (decal.Type == eDecalRectangleAtLocation)
			return false;
		Dest.Set(static_cast<float>(decal.Size));
		Dest.Type = pFloatType;
		return true;

	case DecalMembers::Width:
		if (decal.Type != eDecalRectangleAtLocation)
			return false;
		Dest.Set(static_cast<float>(decal.Size));
		Dest.Type = pFloatType;
		return true;

	case DecalMembers::Length:
		if (decal.Type != eDecalRectangleAtLocation)
			return false;
		Dest.Set(static_cast<float>(decal.Length));
		Dest.Type = pFloatType;
		return true;

	case DecalMembers::ArcStart:
		if (!IsDecalCone(decal))
			return false;
		Dest.Set(decal.X);
		Dest.Type = pFloatType;
		return true;

	case DecalMembers::ArcEnd:
		if (!IsDecalCone(decal))
			return false;
		Dest.Set(decal.Z);
		Dest.Type = pFloatType;
		return true;

	case DecalMembers::Color:
		Dest.DWord = decal.Color;
		Dest.Type = pArgbType;
		return true;

	case DecalMembers::Visible:
		Dest.Set(IsDecalVisible(decal));
		Dest.Type = pBoolType;
		return true;

	case DecalMembers::TimeLeft:
		if (decal.ExpireTime <= 0)
			return false;
		Dest.UInt64 = std::max<int64_t>(decal.ExpireTime - _time64(nullptr), 0) * 1000;
		Dest.Type = pTimeStampType;
		return true;

	case DecalMembers::Inside:
	case DecalMembers::DistanceToEdge:
	{
		// Circles only; the orientation of rectangles and cones is unknown.
		CVector3 center;
		if (!IsDecalCircle(decal) || !pLocalPlayer || !GetDecalCenter(decal, center))
			return false;

		float distance = GetDistance(pLocalPlayer->X, pLocalPlayer->Y, center.X, center.Y);
		float radius = static_cast<float>(decal.Size);

		if (static_cast<DecalMembers>(pMember->ID) == DecalMembers::Inside)
		{
			Dest.Set(distance <= radius);
			Dest.Type = pBoolType;
		}
		else
		{
			Dest.Set(std::abs(distance - radius));
			Dest.Type = pFloatType;
		}
		return true;
	}

	default:
		return false;
	}
}

bool MQDecalType::ToString(MQVarPtr VarPtr, char* Destination)
{
	std::shared_ptr<DecalIndicatorEntry> pDecal = VarPtr.Get<DecalIndicatorEntry>();
	if (!pDecal)
		return false;

	strcpy_s(Destination, MAX_STRING, GetDecalName(*pDecal));
	return true;
}

MQTypeVar MQDecalType::MakeTypeVar(const DecalIndicatorEntry* pDecal)
{
	MQTypeVar Dest;
	Dest.Type = pDecalType;
	if (pDecal)
		Dest.Set(*pDecal);
	return Dest;
}

const DecalIndicatorEntry* MQDecalType::FindDecalOnSpawn(uint32_t spawnId)
{
	if (GetGameState() != GAMESTATE_INGAME)
		return nullptr;

	for (const DecalIndicatorEntry& decal : DecalIndicatorManager::Instance().Decals)
	{
		if (IsDecalOnSpawn(decal) && decal.ID == spawnId)
			return &decal;
	}

	return nullptr;
}

bool MQDecalType::dataDecal(const char* szIndex, MQTypeVar& Ret)
{
	Ret.Type = pDecalType;
	int index = szIndex[0] ? GetIntFromString(szIndex, 0) - 1 : 0;
	std::vector<DecalIndicatorEntry> decals = FindDecals({});
	if (index >= 0 && index < static_cast<int>(decals.size()))
		Ret.Set(decals[index]);
	return true;
}

bool MQDecalType::dataDecalCount(const char* szIndex, MQTypeVar& Ret)
{
	Ret.Set(static_cast<int>(FindDecals(szIndex).size()));
	Ret.Type = pIntType;
	return true;
}

} // namespace mq::datatypes
