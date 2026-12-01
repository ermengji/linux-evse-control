#include "command_processor.h"
#include <iostream>
#include <string>
int main(){
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    evse::CommandProcessor processor(1);
    std::string requestText;
    while(std::getline(std::cin,requestText)){
        const std::string responseText =processor.process(requestText);
        std::cout << responseText << std::endl;
    }
    return 0;
}