#include "bridge.hpp"
// Same actual production derived category shape as sema/semantic_graph.h.
class SemanticError : public std::runtime_error {
    unsigned location_;
public:
    SemanticError(unsigned location,const char* message)
        :std::runtime_error(message),location_(location){}
};
void throw_runtime(const std::string& text){throw std::runtime_error(text);}
void throw_length(){throw std::length_error("length limit");}
void throw_invalid(){throw std::invalid_argument("invalid parameter");}
void throw_semantic(){throw SemanticError(42u,"semantic diagnostic");}
