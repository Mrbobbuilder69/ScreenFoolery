#include "arduinoutils.h"
#include "commands.h"

//#########################
//Command processing
//#########################

size_t written_chars = 0;
bool discarding = false;
char command_buf[serialcommands::CHAR_BUF_MAX+1];
const char* arg_strings[serialcommands::MAX_ARGS];
//Probably doesn't need error handling since nothing will depend on this(might need to change later if something does but I dont't want to make more error codes right now)

static commanderror TokeniseCommandBuffer(const char** argArray, size_t& used_args){
    using namespace serialcommands;
    //Tokenise the input stream and make sure the arguments aren't being misread
    size_t argPos = 0;
    for(size_t i = 0; i<written_chars;i++){
        if(command_buf[i] == ' '){
            if(argPos == i){
                argPos = i+1;
                continue;
            }
            //make sure no extra arguments are taken
            if((used_args+1) > MAX_ARGS){
                return commanderror::MaxArgsExceeded;
            }
            //replace the found seperator with \0 character for the C string comparison functions
            command_buf[i] = '\0';
            //store the adress of the startpoint of the argument ant set the new startpoint
            argArray[used_args] = &command_buf[argPos];
            used_args++;
            argPos = i+1;
        }
    }
    //Make sure that the last token is processed(oops)
    
    if(argPos < written_chars){
        if((used_args+1) > MAX_ARGS){
            return commanderror::MaxArgsExceeded;
        }
        argArray[used_args] = &command_buf[argPos];
        used_args++;   
    }
    return commanderror::Ok;
}
static commanderror CallCommand(const char** argArray, size_t& used_args){
    using namespace serialcommands;
    //Check the command is valid and send off the command if it is
    for(size_t i = 0; i<command_count; i++){
        const command& current_command = command_list[i];
        //Oops, forgot that cstrings don't compare the same(direct equality compares adresses)
        if(strcmp(current_command.call_id, argArray[0]) == 0){
            if((used_args-1) != current_command.arg_count){
                return commanderror::InvalidArgs;
            }
            (current_command.arg_count == 0) ?
              current_command.command(0, nullptr)
             :current_command.command(used_args-1, &argArray[1]);
             return commanderror::Ok;
        }
    }
    return commanderror::InvalidCommand;
}

static void ParseCommandBuffer(){
    Serial.println("---------");
    size_t used_args = 0;
    commanderror tokenise_result = TokeniseCommandBuffer(arg_strings,used_args);
    if(tokenise_result != commanderror::Ok){
        PrintCommandError(tokenise_result);
        Serial.println("---------");
        written_chars = 0;
        return;
    }
    if(used_args == 0) return;
    commanderror call_result = CallCommand(arg_strings, used_args);
    if(call_result != commanderror::Ok){
        PrintCommandError(call_result);
        Serial.println("---------");
        written_chars = 0;
        return;
    }
    Serial.println("---------");
    written_chars = 0;
}


//Brain damage time here, fixed this with claude, in future rewrite this yourself
void serialcommands::ReadSerialCommands(){
    //1. Check if there's any data in the serial link, read it, and pass it to the buffer
    //a while loop only reads bytes that have already arrived, so it doesn't block the arduino either
    while(Serial.available() > 0){
        char data = static_cast<char>(Serial.read());
        if(discarding){
            if(data == '\n'){
                discarding = false;
            }
            continue;
        }
        
        if(data == '\r') continue;
        //command is finished, handle the command and reset the buffer
        else if(data == '\n'){
            if(written_chars > 0){
                command_buf[written_chars] = '\0';//always make sure the line ends with a null terminator
                ParseCommandBuffer();
            }
            continue;
        }
        //If the buffer is exceeded we have to KEEP reading in all the text until the next newline character is found, but we ignore all the text we read in
        if(written_chars >= CHAR_BUF_MAX-1){
            Serial.println("ERROR::COMMAND::Text buffer has exceeded capacity, resetting and ignoring");
            written_chars = 0;
            discarding = true;
            continue;
        }
        command_buf[written_chars] = data;
        written_chars ++;
    }
}
