#pragma once

namespace isl
{
	// Vanilla values of a LIGH base we converted.
	struct BaseInfo
	{
		float fade;
		float radius;
	};

	// Converts every eligible LIGH record. Run once at kDataLoaded.
	void ConvertBases();

	// Lookup is lock-free: the table is frozen after ConvertBases().
	const BaseInfo* FindBase(RE::FormID a_id);
}
