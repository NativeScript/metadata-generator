import {
  class as Class,
  delete as Delete,
  both,
  bothStruct,
  delete_first,
  pick,
  FRUIT_PEAR,
  set_logger,
  stat,
  statStruct,
  string as StringUnion,
  use_both,
  with as with_,
} from "ns:native/shared/test";
import type { number as Num, string as Str } from "ns:native/shared/test";
import type { NativeModules } from "ns:native";

const size: number = stat("a.txt", null) + new statStruct().size;
const result: both = use_both(new bothStruct({ a: size }));
const isPear: boolean = pick(1) === FRUIT_PEAR;
const instance = new Class();
const first: Num = { number: instance.in };
const second: Str = new StringUnion({ i: result.b });
const third: Delete = delete_first;
with_(null, first, second, third, 1, 2);

declare const logger: Parameters<typeof set_logger>[0];
set_logger(logger, null);

export const module: NativeModules["ns:native/shared/test"]["pick"] = pick;
export { isPear };

// @ts-expect-error: the function takes the other struct
use_both(result);
// @ts-expect-error: a pointer is not a number
stat(1, null);
