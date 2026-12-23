// A program over the shop with a mistake on each line that ends in `// refused`, and none on any other: types.test.ts
// holds the compiler to refuse those lines alone (DS-1367). It is never run.
import { Customer, Item, Order, Party, ShopStore, type Status } from "../../../build/typescript/shop_generated/typescript/shop.js";

export const mistakes = async (): Promise<void> => {
  const store = await ShopStore.open(new ArrayBuffer(0));
  const ana = new Customer(store, "ana", { email: "ana@shop.example", vip: true });
  const item = new Item(store, "IT-1", { tags: new Set(["new"]), stock: { madrid: 1 } });
  const order = new Order(store, "first", { placedBy: ana, items: [item], lines: [{ item: "IT-1" }] });
  new Order(store, "second", { totl: 5 });  // refused
  new Order(store, "second", { status: "lost" });  // refused
  new Party(store, "p");  // refused
  new ShopStore();  // refused
  const party: Party | undefined = store.find(Party, "ana"), found: Order | undefined = store.find(Order, "first");
  store.find(Order, "first").total = 5;  // refused
  order.totl = 5;  // refused
  order.total = "5";  // refused
  order.status = "lost";  // refused
  const status: Status | undefined = order.status;
  order.placedBy = item;  // refused
  order.placedBy = "ana";
  order.items.add(ana);  // refused
  order.items.add("IT-9");
  order.items = [ana];  // refused
  ana.orders = [order];  // refused
  ana.orders.push(order);  // refused
  ana.aliases?.push("a");  // refused
  item.tags?.add("sale");  // refused
  item.marks = ["cold", "urgent"];
  item.marks = ["lost"];  // refused
  item.marks?.has("lost");  // refused
  ana.name = "eve";  // refused
  for (const each of store.all(Item)) each.price = (each.price ?? 0) + 1;
  for (const { entity } of store.check()) if (entity instanceof Order) entity.items.clear();
  void [party, found, status];
};
