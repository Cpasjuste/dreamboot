//
// Replace the libstdc++ handler, which only prints the name of the exception, but uses 40 KB of code
//

#include <cstdlib>

namespace __gnu_cxx {
    void __verbose_terminate_handler() {
        abort();
    }
}
