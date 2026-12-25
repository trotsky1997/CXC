struct Box { int value; int tag; };
int main(){
    Box first{7,11};
    Box second{13,17};
    first.value=42;
    second.tag=19;
    if(first.tag!=11) return 1;
    if(second.value!=13) return 2;
    if(second.tag!=19) return 3;
    return first.value;
}
