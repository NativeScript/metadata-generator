#pragma once

@interface Shape
@end

typedef void (^completion)(int code);
void draw(Shape* shape, completion done);
int plain_c(int value);
