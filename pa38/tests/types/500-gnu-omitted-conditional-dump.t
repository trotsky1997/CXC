int omitted(int condition, int fallback) { return condition ?: fallback; }
int nested(int condition, int fallback) { return (condition ?: fallback) ?: 7; }
int explicit(int condition, int selected, int fallback) { return condition ? selected : fallback; }
