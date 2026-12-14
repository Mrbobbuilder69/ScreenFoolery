#include "commands.h"


//#########################
//General commands
//#########################

COMMAND(generalcommands::HelloThere){
    Serial.println("General kenobi ACK ACK ACK");
}
COMMAND(generalcommands::Help){
    using namespace serialcommands;
    Serial.println("Availible commands:");
    for(size_t i = 0; i<command_count; i++){
        Serial.print(command_list[i].call_id);
        Serial.print(", ");
        Serial.print(command_list[i].arg_count);
        Serial.print(" arguments: "); 
        Serial.println(command_list[i].description);
    }
}

//#########################
//OLED commands
//#########################


//#########################
//The command list
//#########################

const serialcommands::command serialcommands::command_list[] = {
    //The help command
    {"help", "The command you just called! Lists and describes all valid commands", 0, generalcommands::Help},    
    //Your move
    {"Hello::There!", "You are a bold one...", 0, generalcommands::HelloThere}
        
    
    
    
};

const size_t serialcommands::command_count = sizeof(serialcommands::command_list)/sizeof(serialcommands::command);

