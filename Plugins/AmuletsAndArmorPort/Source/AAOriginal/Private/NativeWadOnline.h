#pragma once
#include "CoreMinimal.h"

class ANativeWadPlayer;
class UNativeWadCoopSession;

namespace NativeWadOnline
{
#if WITH_DEV_AUTOMATION_TESTS
    // A test can exercise the real roster without ever signing in or travelling.
    struct FTestBrowser
    {
        TArray<FString> Rows;
        int32 Selection=INDEX_NONE;
        int32 Searches=0;
        bool bConfigured=false;
    };
    extern AAORIGINAL_API FTestBrowser* TestBrowser;
#endif
    // Direct-IP mode remains the default even with the EOS plugin installed.
    bool Enabled();
    bool Begin(ANativeWadPlayer& Player,bool bHost,const FString& Hero,int32 Class,FString& Error);
    void Choose(const UObject& Context,int32 Index);
    void Close(UNativeWadCoopSession& Session);
    void Cancel(const UObject& Context);
    FString Status(const UObject& Context);
    const TArray<FString>* Games(const UObject& Context);
    FString Owner(const UNativeWadCoopSession& Session);
    bool MemberKey(const UNativeWadCoopSession& Session,ANativeWadPlayer& Guest,FGuid& Key);

    AAORIGINAL_API FString RouteUser(const FString& Route);
    AAORIGINAL_API FString ProductUser(const FString& EOSIdentity);
    AAORIGINAL_API FString Listing(const FString& Host,const FString& Protocol,int32 Capacity,int32 Open);
}
