#pragma once
#include <windows.h>
#include <stdexcept>
// Impersonate a restricted token only in CI self-tests. No privileges granted.
class RestrictedTest {
 HANDLE source=nullptr, limited=nullptr;
 bool active=false;
public:
 RestrictedTest(){
  if(!OpenProcessToken(GetCurrentProcess(),TOKEN_DUPLICATE|TOKEN_QUERY,&source))
   throw std::runtime_error("Open token failed");
  if(!CreateRestrictedToken(source,DISABLE_MAX_PRIVILEGE|LUA_TOKEN,0,nullptr,0,nullptr,0,nullptr,&limited)){
   CloseHandle(source);throw std::runtime_error("Restricted token failed");
  }
  CloseHandle(source);source=nullptr;
  if(!ImpersonateLoggedOnUser(limited)){CloseHandle(limited);throw std::runtime_error("Impersonation failed");}
  active=true;
  BOOL member=TRUE;SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID admin=nullptr;
  bool ok=AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admin)!=0;
  if(ok){ok=CheckTokenMembership(nullptr,admin,&member)!=0;FreeSid(admin);}
  if(!ok||member){RevertToSelf();CloseHandle(limited);active=false;throw std::runtime_error("Admin SID still active");}
 }
 ~RestrictedTest(){if(active){RevertToSelf();CloseHandle(limited);}}
 RestrictedTest(const RestrictedTest&)=delete;
};

inline void require_standard_user(){
 HANDLE processToken=nullptr;
 if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&processToken))throw std::runtime_error("Cannot inspect process token");
 TOKEN_ELEVATION elevation{};TOKEN_ELEVATION_TYPE type=TokenElevationTypeDefault;DWORD n=0;
 bool ok=GetTokenInformation(processToken,TokenElevation,&elevation,sizeof(elevation),&n)!=0&&
 GetTokenInformation(processToken,TokenElevationType,&type,sizeof(type),&n)!=0;
 CloseHandle(processToken);
 SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID admin=nullptr;BOOL member=TRUE;
 if(!AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admin))throw std::runtime_error("Admin SID unavailable");
 BOOL membership=CheckTokenMembership(nullptr,admin,&member);FreeSid(admin);
 if(!ok||!membership||member||elevation.TokenIsElevated||type!=TokenElevationTypeDefault)
   throw std::runtime_error("Run from a real non-admin standard user, not a filtered administrator");
}
