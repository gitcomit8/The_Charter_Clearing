#pragma once

#include "CoreMinimal.h"
#include "Styling/CoreStyle.h"

namespace CharterTheme
{
	// Spec v2.0 Cozy Parchment Palette
	inline const FLinearColor ParchmentBg     = FLinearColor(0.961f, 0.922f, 0.863f, 0.95f); // #F5EBDC @ 95%
	inline const FLinearColor ParchmentDark   = FLinearColor(0.882f, 0.816f, 0.725f, 0.98f); // #E1D0B9
	inline const FLinearColor SlateText       = FLinearColor(0.169f, 0.176f, 0.259f, 1.00f); // #2B2D42
	inline const FLinearColor ForestAccent    = FLinearColor(0.298f, 0.584f, 0.424f, 1.00f); // #4C956C
	inline const FLinearColor ForestAccentHv  = FLinearColor(0.353f, 0.659f, 0.486f, 1.00f);
	inline const FLinearColor AmberWarning    = FLinearColor(0.878f, 0.624f, 0.243f, 1.00f); // #E09F3E
	inline const FLinearColor CrimsonError    = FLinearColor(0.620f, 0.165f, 0.169f, 1.00f); // #9E2A2B
	inline const FLinearColor DisabledGrey    = FLinearColor(0.659f, 0.643f, 0.620f, 1.00f); // #A8A49E
	inline const FLinearColor BorderBrown     = FLinearColor(0.451f, 0.365f, 0.278f, 0.85f);
	inline const FLinearColor ModalBackdrop   = FLinearColor(0.080f, 0.080f, 0.110f, 0.55f);
	inline const FLinearColor WhiteText       = FLinearColor(0.985f, 0.975f, 0.955f, 1.00f);

	// Typography (Roboto bundled with UE5)
	inline FSlateFontInfo HeaderFont(int32 Size = 18)
	{
		return FCoreStyle::GetDefaultFontStyle("Bold", Size);
	}

	inline FSlateFontInfo BodyFont(int32 Size = 14)
	{
		return FCoreStyle::GetDefaultFontStyle("Regular", Size);
	}

	inline FSlateFontInfo NumberFont(int32 Size = 15)
	{
		return FCoreStyle::GetDefaultFontStyle("Bold", Size);
	}

	inline FLinearColor SeasonGroundColor(int32 SeasonIndex)
	{
		switch (SeasonIndex)
		{
		case 0: return FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("98C9A3"))); // Spring
		case 1: return FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("52B788"))); // Summer
		case 2: return FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("D4A373"))); // Autumn
		case 3: return FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("DCEEF8"))); // Winter
		default: return FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("98C9A3")));
		}
	}
}
