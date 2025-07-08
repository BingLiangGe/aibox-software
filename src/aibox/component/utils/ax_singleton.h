#ifndef _AX650N_AIBOX_COMPONENT_UTILS_AXSINGLETON_H_
#define _AX650N_AIBOX_COMPONENT_UTILS_AXSINGLETON_H_

#include <stdio.h>
#include <unistd.h>
#include <type_traits>
#include <typeinfo>
#include "ax_base_type.h"

/* https://stackoverflow.com/questions/34519073/inherit-singleton */
template <typename T>
class AXSingleton {
public:
    static T *GetInstance() noexcept(std::is_nothrow_constructible<T>::value) {
        static T instance;
        static AX_BOOL sbInit = AX_FALSE;
        if (!sbInit) {
            if (!instance.InitOnce()) {
                /*
                    [ISSUE  ] GetInstance()->fn,  if GetInstance return nullptr, then SIGSEGV definitely.
                    [WR     ] If InitOnce fail, quit immediately. We cannot throw exception here because GetInstance declared as noexcept
                    [SUGGEST] Keep AXSingleton::InitOnce always return AX_TRUE, move initialization to derived class, for example:
                                  class CDerivedClass :  public AXSingleton<CDerivedClass> {
                                        friend class AXSingleton<CDerivedClass>;
                                    public:
                                        AX_BOOL Init(AX_VOID);
                                  }

                                  // Be careful for the sequence and thread safe, invoke before used.
                                  if (!CDerivedClass::GetInstance()->Init()) {
                                    // TODO:
                                  }
                */
                printf("Create singleton instance fail, please check %s::InitOnce\n", typeid(instance).name());
                _exit(0);
            } else {
                sbInit = AX_TRUE;
            }
        }
        return &instance;
    };

protected:
    AXSingleton(AX_VOID) noexcept = default;
    virtual ~AXSingleton(AX_VOID) = default;

    virtual AX_BOOL InitOnce() {
        return AX_TRUE;
    };

private:
    AXSingleton(const AXSingleton &rhs) = delete;
    AXSingleton &operator=(const AXSingleton &rhs) = delete;
};

#endif // _AX650N_AIBOX_COMPONENT_UTILS_AXSINGLETON_H_
