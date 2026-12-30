// The part of the runtimes' "ns:interop" that generated typings refer to
declare module "ns:interop" {
  export interface Pointer {
    toNumber(): number;
  }
  export interface Reference<T> {
    value: T;
  }
  export interface FunctionReference<T> {
    (...parameters: any[]): any;
  }
  export interface StructType<T> {
    new (fields?: { [K in keyof T]?: unknown }): T;
  }
}

declare module "ns:native" {
  interface NativeModules {}
}
