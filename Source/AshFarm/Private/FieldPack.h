#pragma once

#include "CoreMinimal.h"

class AFarmPlayerController;
class SWidget;

namespace FieldPack
{
    // An 800 x 540 Slate surface shared by the desktop viewport and the in-world panel.
    TSharedRef<SWidget> Build(AFarmPlayerController* PC, bool bVR);
}
