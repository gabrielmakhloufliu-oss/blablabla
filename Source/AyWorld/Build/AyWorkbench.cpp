#include "Build/AyWorkbench.h"
#include "Inventory/AyInventoryComponent.h"
#include "Components/StaticMeshComponent.h"

#define LOCTEXT_NAMESPACE "AyCraft"

namespace AyCraft
{
	TArray<FAyRecipe> DefaultRecipes()
	{
		const FText Tools = LOCTEXT("CatTools", "Outils");
		const FText Mats = LOCTEXT("CatMaterials", "Matériaux");
		const FText Build = LOCTEXT("CatBuild", "Construction");
		TArray<FAyRecipe> R;
		auto Add = [&R](FName Out, int32 N, const FText& Cat, FName Tool, std::initializer_list<FAyIngredient> In, const FText& Desc,
			std::initializer_list<FAyIngredient> By = {})
		{
			FAyRecipe X;
			X.Output = Out;
			X.OutputCount = N;
			X.Category = Cat;
			X.Tool = Tool;
			X.Inputs = In;
			X.Byproducts = By;
			X.Description = Desc;
			R.Add(X);
		};
		auto I = [](FName Item, int32 Count) { FAyIngredient G; G.Item = Item; G.Count = Count; return G; };
		using namespace AyItems;
		Add(Plank, 4, Mats, Saw, { I(Wood, 1) }, LOCTEXT("RPlank", "Un rondin refendu à la scie. Planchers, bardage, rampes. (Aussi : scier un rondin posé.)"), { I(Bark, 1) });
		Add(Beam, 1, Mats, Saw, { I(Wood, 1) }, LOCTEXT("RBeam", "Rondin équarri : poteaux, sablières, chevrons."));
		Add(Handle, 2, Mats, TEXT("Knife"), { I(Wood, 1) }, LOCTEXT("RHandle", "Deux manches taillés au couteau dans un rondin."));
		Add(Rope, 2, Mats, NAME_None, { I(Bark, 2) }, LOCTEXT("RRope", "Lanières d'écorce tressées."));
		Add(StoneBrick, 1, Mats, Chisel, { I(Stone, 1) }, LOCTEXT("RBrick", "Pierre brute dressée au ciseau. (Aussi : tailler une pierre posée.)"));
		Add(Adobe, 6, Mats, NAME_None, { I(Soil, 2), I(Clay, 1), I(BucketWater, 1) }, LOCTEXT("RAdobe", "Terre, argile et eau moulées puis séchées."), { I(Bucket, 1) });
		Add(BucketWater, 1, Mats, NAME_None, { I(Bucket, 1), I(Snow, 3) }, LOCTEXT("RMelt", "Neige fondue dans le seau."));
		Add(Shingles, 2, Build, Saw, { I(Plank, 3) }, LOCTEXT("RShingles", "Bardeaux de mélèze cloués en panneaux de 1,2 m : toiture."));
		Add(Door, 1, Build, Saw, { I(Plank, 6), I(Rope, 1) }, LOCTEXT("RDoor", "Porte à écharpe, gonds de corde. S'ouvre avec E."));
		Add(Window, 1, Build, Saw, { I(Plank, 3), I(Rope, 1) }, LOCTEXT("RWindow", "Fenêtre à volets, sans vitre."));
		Add(HouseKit, 1, Build, Hammer, { I(StoneBrick, 60), I(Plank, 20), I(Beam, 12), I(Shingles, 30), I(Door, 1) },
			LOCTEXT("RHouseKit", "Une maisonnette de pierre de 5 × 4 m prête à monter : pose-la d'un clic, elle se bâtit pierre après pierre."));
		Add(Pickaxe, 1, Tools, NAME_None, { I(Handle, 1), I(Flint, 2), I(Rope, 1) }, LOCTEXT("RPickaxe", "Casse la roche et les rochers ; creuse le sol dur."));
		Add(Shovel, 1, Tools, NAME_None, { I(Handle, 1), I(Plank, 1), I(Rope, 1) }, LOCTEXT("RShovel", "Creuse terre, sable, gravier, argile et neige."));
		Add(Rake, 1, Tools, NAME_None, { I(Handle, 1), I(Plank, 1) }, LOCTEXT("RRake", "Aplanit le sol au niveau du premier coup."));
		Add(Bucket, 1, Tools, NAME_None, { I(Plank, 3), I(Rope, 1) }, LOCTEXT("RBucket", "Puise et verse l'eau."));
		Add(Saw, 1, Tools, NAME_None, { I(Handle, 1), I(Flint, 3), I(Rope, 1) }, LOCTEXT("RSaw", "Refend les rondins en planches."));
		Add(Chisel, 1, Tools, NAME_None, { I(Handle, 1), I(Quartz, 2), I(Stone, 1) }, LOCTEXT("RChisel", "Taille la pierre brute."));
		Add(Hammer, 1, Tools, NAME_None, { I(Handle, 1), I(Stone, 1), I(Rope, 1) }, LOCTEXT("RHammer", "Démonte les pièces posées."));
		Add(TEXT("Axe"), 1, Tools, NAME_None, { I(Handle, 1), I(Flint, 2), I(Rope, 1) }, LOCTEXT("RAxe", "Abat les arbres : rondins."));
		return R;
	}

	int32 MaxCrafts(const UAyInventoryComponent& Inv, const FAyRecipe& Recipe)
	{
		if (!Recipe.Tool.IsNone() && Inv.CountItem(Recipe.Tool) == 0)
		{
			return 0;
		}
		int32 Max = 999;
		for (const FAyIngredient& In : Recipe.Inputs)
		{
			Max = FMath::Min(Max, In.Count > 0 ? Inv.CountItem(In.Item) / In.Count : Max);
		}
		const int32 Room = Inv.RoomFor(Recipe.Output);
		return FMath::Clamp(FMath::Min(Max, Recipe.OutputCount > 0 ? Room / Recipe.OutputCount : Max), 0, 999);
	}

	int32 Craft(UAyInventoryComponent& Inv, const FAyRecipe& Recipe, int32 Times)
	{
		int32 Done = 0;
		for (; Done < Times && MaxCrafts(Inv, Recipe) > 0; ++Done)
		{
			for (const FAyIngredient& In : Recipe.Inputs)
			{
				Inv.RemoveItem(In.Item, In.Count);
			}
			Inv.AddItem(Recipe.Output, Recipe.OutputCount);
			for (const FAyIngredient& By : Recipe.Byproducts)
			{
				Inv.AddItem(By.Item, By.Count);
			}
		}
		return Done;
	}
}

AAyWorkbench::AAyWorkbench()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Mesh;
}

void AAyWorkbench::BeginPlay()
{
	Super::BeginPlay();
	if (Recipes.Num() == 0)
	{
		Recipes = AyCraft::DefaultRecipes();
	}
}

const TArray<FAyRecipe>& AAyWorkbench::GetRecipes()
{
	if (Recipes.Num() == 0)
	{
		Recipes = AyCraft::DefaultRecipes();
	}
	return Recipes;
}

#undef LOCTEXT_NAMESPACE
