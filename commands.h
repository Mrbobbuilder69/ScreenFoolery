#include "arduinoutils.h"

//Macro for the function signature, otherwise this has to be written out a LOT
#define COMMAND(function) void function(size_t arg_n, const char** args)

//my custom i2c bitbash commands
namespace I2CBBcommands{
    
}

//General-purpose commands(useful for any arduino project)
namespace generalcommands{
    COMMAND(HelloThere);
    COMMAND(Help);
}