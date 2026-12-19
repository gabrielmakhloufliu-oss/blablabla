#include "AyPlaySettingsLibrary.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "GenericPlatform/GenericApplication.h"

void UAyPlaySettingsLibrary::SetPlayInNewWindow()
{
	FDisplayMetrics Display;
	FDisplayMetrics::RebuildDisplayMetrics(Display);

	ULevelEditorPlaySettings* S = GetMutableDefault<ULevelEditorPlaySettings>();
	S->LastExecutedPlayModeType = PlayMode_InEditorFloating;
	S->NewWindowWidth = Display.PrimaryDisplayWidth;
	S->NewWindowHeight = Display.PrimaryDisplayHeight;
	S->CenterNewWindow = true;
	S->AdditionalLaunchParameters.Empty();

	FPropertyChangedEvent Changed(ULevelEditorPlaySettings::StaticClass()->FindPropertyByName(
		GET_MEMBER_NAME_CHECKED(ULevelEditorPlaySettings, LastExecutedPlayModeType)));
	S->PostEditChangeProperty(Changed);
	S->SaveConfig();
}

FString UAyPlaySettingsLibrary::DescribePlaySettings()
{
	const ULevelEditorPlaySettings* S = GetDefault<ULevelEditorPlaySettings>();
	const UEnum* Mode = StaticEnum<EPlayModeType>();
	return FString::Printf(TEXT("%s | %dx%d"),
		Mode ? *Mode->GetNameStringByValue(S->LastExecutedPlayModeType) : TEXT("?"),
		S->NewWindowWidth, S->NewWindowHeight);
}
