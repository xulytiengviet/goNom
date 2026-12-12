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
