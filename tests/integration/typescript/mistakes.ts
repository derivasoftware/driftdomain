// A program over the shop with a mistake on each line that ends in `// refused`, and none on any other: types.test.ts
// holds the compiler to refuse those lines alone (DS-1367). It is never run.
import * as shop from "../../../build/typescript/shop_generated/typescript/shop.js";

export const mistakes = async (): Promise<void> => {
  const store = await shop.ShopStore.open(new ArrayBuffer(0));
  const ana = new shop.customer(store, "ana", { email: "ana@shop.example", vip: true });
  const item = new shop.item(store, "IT-1", { tags: new Set(["new"]), stock: { madrid: 1 } });
  const order = new shop.order(store, "first", { placed_by: ana, items: [item], lines: [{ item: "IT-1" }] });
  new shop.order(store, "second", { totl: 5 });  // refused
  new shop.order(store, "second", { status: "lost" });  // refused
  new shop.party(store, "p");  // refused
  new shop.ShopStore();  // refused
  const party: shop.party | undefined = store.find(shop.party, "ana"), found: shop.order | undefined = store.find(shop.order, "first");
  store.find(shop.order, "first").total = 5;  // refused
  order.totl = 5;  // refused
  order.total = "5";  // refused
  order.status = "lost";  // refused
  const status: shop.status | undefined = order.status;
  order.placed_by = item;  // refused
  order.placed_by = "ana";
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
  ana.$name = "eve";  // refused
  for (const each of store.all(shop.item)) each.price = (each.price ?? 0) + 1;
  for (const { entity } of store.check()) if (entity instanceof shop.order) entity.items.clear();
  void [party, found, status];
};
