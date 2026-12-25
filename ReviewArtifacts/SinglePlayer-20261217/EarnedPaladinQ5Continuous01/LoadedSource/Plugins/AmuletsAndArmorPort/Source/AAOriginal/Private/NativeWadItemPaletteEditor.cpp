#include "NativeWadArtEditor.h"
#if WITH_EDITOR
#include "NativeWadImport.h"
#include "Misc/FeedbackContext.h"
#endif
bool UNativeWadArtEditor::RefreshItemPaletteArt(const FString& MapPackage,const FString& ReportPath,bool bApply)
{
#if WITH_EDITOR
    return RefreshNativeWadItemPaletteArt(MapPackage,ReportPath,bApply,*GWarn);
#else
    return false;
#endif
}
