#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
class UWorld;
class UGameInstance;
class ANativeWadPlayer;
class FJsonObject;

namespace NativeWadTownLedger
{
    AAORIGINAL_API void Begin(UGameInstance& Instance);
    AAORIGINAL_API void Begin(UWorld& World);
    AAORIGINAL_API bool IsEnabled(const UWorld& World);
    AAORIGINAL_API int32 Revision(const UWorld& World);
    AAORIGINAL_API TSharedRef<FJsonObject> CaptureJson(const UWorld& World);
    AAORIGINAL_API bool ValidateJson(const FJsonObject& Proof,FString& Error);
    // Captures an attempted native action only in an explicitly enabled session.
    // Default is refused; call Accept only after the native mutation succeeds.
    class AAORIGINAL_API FTransaction
    {
    public:
        FTransaction(ANativeWadPlayer& InPlayer,const TCHAR* Action,bool bBank,int32 Selection,int64 CoinValue=0);
        ~FTransaction();
        void Accept(){bAccepted=true;}
        FTransaction(const FTransaction&)=delete;
        FTransaction& operator=(const FTransaction&)=delete;
    private:
        ANativeWadPlayer* Player=nullptr;
        TWeakObjectPtr<UGameInstance> Instance;
        TSharedPtr<FJsonObject> Row;
        FString Session;
        bool bAccepted=false;
    };
}
